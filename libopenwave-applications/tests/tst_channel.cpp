#include "../ApplicationChannel.h"
#include "../BackgroundRefresh.h"
#include <QtTest>
#include <QTemporaryDir>
#include <QLocalSocket>
#include <QFileInfo>
#include <QProcess>
#include <QElapsedTimer>
#include <QTimer>
#include <sys/socket.h>
#include <thread>
#include <unistd.h>
#undef signals
#include <OpenWave/OpenWaveIdentity.h>

class ChannelTests : public QObject
{
    Q_OBJECT
private slots:
    void jsonDeliveryAndErrors()
    {
        QTemporaryDir runtime;
        QVERIFY(runtime.isValid());
        qputenv("XDG_RUNTIME_DIR", runtime.path().toUtf8());
        QJsonObject received;
        ApplicationChannel launcher(OpenWaveApplications::launcherAddress(),
            [&received](const QJsonObject &message) {
                received = message;
                return message.value("appId") == "files" ? QString() : QStringLiteral("Not installed");
            });
        bool done = false;
        QString error;
        OpenWaveApplications::request(OpenWaveApplications::launcherAddress(),
            {{"command", "launch"}, {"appId", "files"},
             {"arguments", QJsonArray{"/Data/Users/test/Downloads/a file.png"}}}, this,
            [&](const QString &failure) { error = failure; done = true; });
        QTRY_VERIFY(done);
        QVERIFY2(error.isEmpty(), qPrintable(error));
        QCOMPARE(received.value("command").toString(), QStringLiteral("launch"));
        QCOMPARE(received.value("arguments").toArray().first().toString(),
                 QStringLiteral("/Data/Users/test/Downloads/a file.png"));
        QVERIFY(!(QFileInfo(OpenWaveApplications::launcherAddress()).permissions()
                  & (QFile::ReadOther | QFile::WriteOther)));
        done = false;
        OpenWaveApplications::request(OpenWaveApplications::launcherAddress(),
            {{"command", "launch"}, {"appId", "unknown"}}, this,
            [&](const QString &failure) { error = failure; done = true; });
        QTRY_VERIFY(done);
        QCOMPARE(error, QStringLiteral("Not installed"));
    }
    void instanceIsolationAndCleanup()
    {
        QTemporaryDir runtime;
        qputenv("XDG_RUNTIME_DIR", runtime.path().toUtf8());
        int filesQuit = 0, browserQuit = 0;
        const QString files = OpenWaveApplications::instanceAddress(101);
        {
            ApplicationChannel filesEndpoint(files, [&](const QJsonObject &) { ++filesQuit; return QString(); });
            ApplicationChannel browserEndpoint(OpenWaveApplications::instanceAddress(102),
                [&](const QJsonObject &) { ++browserQuit; return QString(); });
            bool done = false;
            OpenWaveApplications::request(files, {{"command", "quit"}}, this,
                [&](const QString &error) { QVERIFY2(error.isEmpty(), qPrintable(error)); done = true; });
            QTRY_VERIFY(done);
            QCOMPARE(filesQuit, 1);
            QCOMPARE(browserQuit, 0);
        }
        QVERIFY(!QFileInfo::exists(files));
        bool done = false;
        int callbacks = 0;
        OpenWaveApplications::request(files, {{"command", "quit"}}, this,
            [&](const QString &error) { QVERIFY(!error.isEmpty()); ++callbacks; done = true; });
        QTRY_VERIFY(done);
        QTest::qWait(30);
        QCOMPARE(callbacks, 1);
    }
    void malformedAndOversizedRequests()
    {
        QTemporaryDir runtime;
        const QString address = runtime.filePath("endpoint");
        int calls = 0;
        ApplicationChannel endpoint(address, [&](const QJsonObject &) { ++calls; return QString(); });
        QLocalSocket socket;
        socket.connectToServer(address);
        QVERIFY(socket.waitForConnected());
        socket.write("not json\n");
        QTRY_VERIFY(socket.canReadLine());
        QVERIFY(socket.readLine().contains("Invalid application request"));
        QCOMPARE(calls, 0);
        QLocalSocket oversized;
        oversized.connectToServer(address);
        QVERIFY(oversized.waitForConnected());
        oversized.write(QByteArray(17000, 'x'));
        QTRY_COMPARE(oversized.state(), QLocalSocket::UnconnectedState);
        QCOMPARE(calls, 0);
    }
    void refreshEndsWhenEverybodyIsDone()
    {
        QTemporaryDir runtime;
        const QString address = runtime.filePath("endpoint");
        int others = 0, answers = 0;
        ApplicationChannel endpoint(address, [&](const QJsonObject &) { ++others; return QString(); });
        const auto refresh = [&] {
            OpenWaveApplications::request(address, {{"command", "refresh"}}, this,
                [&](const QString &error) { QVERIFY2(error.isEmpty(), qPrintable(error)); ++answers; });
        };
        // Nobody wants to know: it can sleep again at once.
        refresh();
        QTRY_COMPARE(answers, 1);

        BackgroundRefresh mail;
        auto *news = new BackgroundRefresh(this);
        QSignalSpy mailAsked(&mail, &BackgroundRefresh::requested), newsAsked(news, &BackgroundRefresh::requested);
        refresh();
        QTRY_COMPARE(newsAsked.size(), 1);
        QCOMPARE(mailAsked.size(), 1);
        mail.done();
        mail.done();
        QTest::qWait(200);
        QCOMPARE(answers, 1);
        // One that disappears has nothing more to do either.
        delete news;
        QTRY_COMPARE(answers, 2);

        // Somebody who is done right away
        connect(&mail, &BackgroundRefresh::requested, &mail, &BackgroundRefresh::done);
        refresh();
        QTRY_COMPARE(answers, 3);
        QCOMPARE(mailAsked.size(), 2);
        QCOMPARE(others, 0);
    }
    void gracefulProcessShutdown()
    {
        QTemporaryDir runtime;
        qputenv("XDG_RUNTIME_DIR", runtime.path().toUtf8());
        QProcess files, browser;
        const QString executable = QCoreApplication::applicationFilePath();
        files.start(executable, {"--instance"});
        browser.start(executable, {"--instance"});
        QVERIFY(files.waitForStarted());
        QVERIFY(browser.waitForStarted());
        const QString endpoint = OpenWaveApplications::instanceAddress(files.processId());
        QTRY_VERIFY(QFileInfo::exists(endpoint));
        bool done = false;
        OpenWaveApplications::request(endpoint, {{"command", "quit"}}, this,
            [&](const QString &error) { QVERIFY2(error.isEmpty(), qPrintable(error)); done = true; });
        QTRY_VERIFY(done);
        QTRY_COMPARE(files.state(), QProcess::NotRunning);
        QCOMPARE(files.exitStatus(), QProcess::NormalExit);
        QCOMPARE(files.exitCode(), 0);
        QCOMPARE(browser.state(), QProcess::Running);
        QVERIFY(!QFileInfo::exists(endpoint));
        OpenWaveApplications::request(OpenWaveApplications::instanceAddress(browser.processId()),
            {{"command", "quit"}}, this, [](const QString &) {});
        QTRY_COMPARE(browser.state(), QProcess::NotRunning);
    }
    void askedToEndWhileItStarts_data()
    {
        QTest::addColumn<QString>("kind");
        QTest::addColumn<int>("after");
        QTest::newRow("before there is an application") << "--slow-start" << 150;
        QTest::newRow("while it runs") << "--instance" << 500;
        QTest::newRow("while it processes events before its loop") << "--early-events" << 300;
    }
    void askedToEndWhileItStarts()
    {
        QFETCH(QString, kind);
        QFETCH(int, after);
        QTemporaryDir runtime;
        auto environment = QProcessEnvironment::systemEnvironment();
        environment.insert("XDG_RUNTIME_DIR", runtime.path());
        environment.insert("OPENWAVE_APP_ID", "org.openwave.test");
        QProcess process;
        process.setProcessEnvironment(environment);
        process.start(QCoreApplication::applicationFilePath(), {kind});
        QVERIFY(process.waitForStarted());
        QTest::qWait(after);
        QCOMPARE(process.state(), QProcess::Running);
        process.terminate();
        QVERIFY(process.waitForFinished(3000));
        QCOMPARE(process.exitStatus(), QProcess::NormalExit);
        QCOMPARE(process.exitCode(), 0);
    }
    void othersKeepTheUsualEnd()
    {
        auto environment = QProcessEnvironment::systemEnvironment();
        environment.remove("OPENWAVE_APP_ID");
        QProcess process;
        process.setProcessEnvironment(environment);
        process.start(QCoreApplication::applicationFilePath(), {"--slow-start"});
        QVERIFY(process.waitForStarted());
        QTest::qWait(100);
        process.terminate();
        QVERIFY(process.waitForFinished(400));
        QCOMPARE(process.exitStatus(), QProcess::CrashExit);
    }
    void aSilentServiceDoesntHoldUpTheEnd()
    {
        QProcess process;
        process.start(QCoreApplication::applicationFilePath(), {"--waiting"});
        QVERIFY(process.waitForFinished(5000));
        QCOMPARE(process.exitStatus(), QProcess::NormalExit);
        QCOMPARE(process.exitCode(), 0);
    }
};

// Calls a service that never answers, and quits after a moment.
static int waiting(QCoreApplication &app)
{
    int ends[2];
    if (socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, ends))
        return 2;
    GSocket *socket = g_socket_new_from_fd(ends[0], nullptr);
    GSocketConnection *stream = g_socket_connection_factory_create_connection(socket);
    GDBusConnection *bus = g_dbus_connection_new_sync(G_IO_STREAM(stream), nullptr, G_DBUS_CONNECTION_FLAGS_NONE, nullptr, nullptr, nullptr);
    if (!bus)
        return 3;
    QElapsedTimer clock;
    bool cancelled = false;
    std::thread caller([&] {
        GError *error = nullptr;
        GVariant *reply = openwave_call(bus, nullptr, "/org/openwave/Silent", "org.openwave.Silent1", "SetSomething",
                                        g_variant_new("(b)", TRUE), nullptr, 20000, &error);
        cancelled = !reply && g_error_matches(error, G_IO_ERROR, G_IO_ERROR_CANCELLED);
        g_clear_error(&error);
    });
    QTimer::singleShot(200, &app, &QCoreApplication::quit);
    app.exec();
    clock.start();
    caller.join();
    char sent[1024];
    const ssize_t size = recv(ends[1], sent, sizeof sent, MSG_DONTWAIT);
    if (!cancelled || clock.elapsed() > 500)
        return 4;
    return QByteArray::fromRawData(sent, size > 0 ? size : 0).contains("SetSomething") ? 0 : 5;
}

int main(int argc, char **argv)
{
    const QByteArray kind = argc > 1 ? argv[1] : "";
    if (kind == "--slow-start")
        usleep(600000);
    QCoreApplication app(argc, argv);
    if (kind == "--waiting")
        return waiting(app);
    if (kind == "--early-events") {
        QElapsedTimer clock;
        for (clock.start(); clock.elapsed() < 700;)
            QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
    }
    if (kind == "--instance" || kind == "--slow-start" || kind == "--early-events") {
        ApplicationChannel endpoint(OpenWaveApplications::instanceAddress(app.applicationPid()),
            [&app](const QJsonObject &) {
                QTimer::singleShot(50, &app, &QCoreApplication::quit);
                return QString();
            });
        return app.exec();
    }
    ChannelTests tests;
    return QTest::qExec(&tests, argc, argv);
}
#include "tst_channel.moc"
