#include "ApplicationChannel.h"
#include "ApplicationsClient.h"
#include "BackgroundRefresh.h"

#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QCoreApplication>
#include <QLocalSocket>
#include <QPointer>
#include <QSocketNotifier>
#include <QTimer>
#include <QDebug>
#include <cerrno>
#include <csignal>
#include <cstdlib>
#include <sys/eventfd.h>
#include <sys/socket.h>
#include <unistd.h>
#undef signals
#include "OpenWaveIdentity.h"

namespace {
constexpr int maximumMessage = 16384;
// appd lets a refresh take 20 seconds.
constexpr int messagePatience = 3000, refreshPatience = 30000;
QString address(const QString &name)
{
    return QDir(qEnvironmentVariable("XDG_RUNTIME_DIR", "/run/ocean")).filePath(name);
}
bool sameUser(QLocalSocket *socket)
{
    struct ucred peer {};
    socklen_t size = sizeof(peer);
    return getsockopt(socket->socketDescriptor(), SOL_SOCKET, SO_PEERCRED, &peer, &size) == 0
        && (peer.uid == geteuid() || openwave_supervised_process(peer.uid, peer.pid, "/run/openwave/appd.pid"));
}

// appd asks an application without an endpoint to end with SIGTERM: one that still starts, for example.
// It ends like any other quit then, as soon as its event loop runs.
int endRequest = -1;

void endRequested(int)
{
    const int saved = errno;
    const quint64 one = 1;
    [[maybe_unused]] const auto written = ::write(endRequest, &one, sizeof(one));
    errno = saved;
}

__attribute__((constructor)) void listenForEnd()
{
    if (!std::getenv("OPENWAVE_APP_ID"))
        return;
    endRequest = eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK);
    if (endRequest < 0)
        return;
    struct sigaction action {};
    action.sa_handler = endRequested;
    action.sa_flags = SA_RESTART;
    sigaction(SIGTERM, &action, nullptr);
}

void watchForEnd()
{
    auto *app = QCoreApplication::instance();
    // The services' answers don't matter any more, and waiting for a slow one would hold up the end.
    QObject::connect(app, &QCoreApplication::aboutToQuit, app, [] { openwave_stop_waiting(); }, Qt::DirectConnection);
    if (endRequest < 0)
        return;
    auto *requested = new QSocketNotifier(endRequest, QSocketNotifier::Read, app);
    QObject::connect(requested, &QSocketNotifier::activated, app, [app, requested] {
        requested->setEnabled(false);
        QCoreApplication::quit();
        // Something can process events before the event loop itself runs, and quitting does nothing then.
        auto *again = new QTimer(app);
        QObject::connect(again, &QTimer::timeout, app, &QCoreApplication::quit);
        again->start(50);
    });
}
}

Q_COREAPP_STARTUP_FUNCTION(watchForEnd)

QString OpenWaveApplications::launcherAddress()
{
    return address(QStringLiteral("openwave-applications.socket"));
}

QString OpenWaveApplications::instanceAddress(qint64 pid)
{
    return address(QStringLiteral("openwave-app-%1.socket").arg(pid));
}

void OpenWaveApplications::request(const QString &path, const QJsonObject &message,
                                  QObject *owner, Completion completion)
{
    auto *socket = new QLocalSocket(owner);
    auto *timeout = new QTimer(socket);
    timeout->setSingleShot(true);
    const auto finish = [socket, timeout, completion = std::move(completion)](const QString &error) {
        if (socket->property("completed").toBool()) return;
        socket->setProperty("completed", true);
        timeout->stop();
        socket->abort();
        socket->deleteLater();
        completion(error);
    };
    QObject::connect(socket, &QLocalSocket::connected, socket, [socket, message, finish] {
        if (!sameUser(socket)) {
            finish(QStringLiteral("Application endpoint belongs to another user."));
            return;
        }
        socket->write(QJsonDocument(message).toJson(QJsonDocument::Compact) + '\n');
    });
    QObject::connect(socket, &QLocalSocket::readyRead, socket, [socket, finish] {
        if (socket->bytesAvailable() > maximumMessage) {
            finish(QStringLiteral("Invalid application response."));
            return;
        }
        if (!socket->canReadLine()) return;
        const QJsonDocument reply = QJsonDocument::fromJson(socket->readLine());
        if (!reply.isObject() || !reply.object().contains(QStringLiteral("error")))
            finish(QStringLiteral("Invalid application response."));
        else finish(reply.object().value(QStringLiteral("error")).toString());
    });
    QObject::connect(socket, &QLocalSocket::errorOccurred, socket,
        [finish](QLocalSocket::LocalSocketError) {
            finish(QStringLiteral("Application manager or instance is unavailable."));
        });
    QObject::connect(timeout, &QTimer::timeout, socket, [finish] {
        finish(QStringLiteral("Application request timed out."));
    });
    timeout->start(2000);
    socket->connectToServer(path);
}

void OpenWaveApplications::launch(const QString &appId, const QStringList &arguments,
                                 QObject *owner, Completion completion)
{
    auto *client = new ApplicationsClient(owner);
    client->launch(appId, arguments, [client, completion = std::move(completion)](const QVariantList &, const QString &error) {
        completion(error);
        client->deleteLater();
    });
}

ApplicationChannel::ApplicationChannel(const QString &path, Handler handler, QObject *parent)
    : QObject(parent)
{
    m_server.setSocketOptions(QLocalServer::UserAccessOption);
    if (!m_server.listen(path) && m_server.serverError() == QAbstractSocket::AddressInUseError) {
        QLocalSocket probe;
        probe.connectToServer(path);
        if (!probe.waitForConnected(100)) {
            QLocalServer::removeServer(path);
            m_server.listen(path);
        }
    }
    if (!m_server.isListening())
        qWarning().noquote() << "Application endpoint:" << m_server.errorString();
    connect(&m_server, &QLocalServer::newConnection, this, [this, handler] {
        while (auto *socket = m_server.nextPendingConnection()) {
            socket->setParent(this);
            if (!sameUser(socket)) { socket->abort(); socket->deleteLater(); continue; }
            connect(socket, &QLocalSocket::disconnected, socket, &QObject::deleteLater);
            auto *patience = new QTimer(socket);
            connect(patience, &QTimer::timeout, socket, [socket] { socket->abort(); socket->deleteLater(); });
            patience->start(messagePatience);
            connect(socket, &QLocalSocket::readyRead, socket, [socket, patience, handler] {
                if (socket->property("handled").toBool()) return;
                if (socket->bytesAvailable() > maximumMessage) { socket->abort(); return; }
                if (!socket->canReadLine()) return;
                socket->setProperty("handled", true);
                const QJsonDocument message = QJsonDocument::fromJson(socket->readLine());
                const auto answer = [socket = QPointer(socket)](const QString &error) {
                    if (!socket) return;
                    socket->write(QJsonDocument(QJsonObject{{"error", error}})
                                  .toJson(QJsonDocument::Compact) + '\n');
                    socket->disconnectFromServer();
                };
                if (message.object().value(QStringLiteral("command")).toString() == QLatin1String("refresh")) {
                    patience->start(refreshPatience);
                    BackgroundRefresh::request([answer] { answer(QString()); });
                    return;
                }
                answer(message.isObject() ? handler(message.object()) : QStringLiteral("Invalid application request."));
            });
        }
    });
}
