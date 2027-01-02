// A file "stranger" or "reader" in the folder of the tests makes this program an application that may do less.
#include "ContactsModel.h"
#include "ContactsOrder.h"
#include <QAbstractItemModelTester>
#include <QBuffer>
#include <QDir>
#include <QFile>
#include <QPainter>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <signal.h>

class ContactsTest : public QObject
{
    Q_OBJECT
    Contacts m_own;

    // Waits for the answer
    struct Said { QVariant answer; QString error; bool there = false; };
    template<typename Ask> Said wait(Ask ask)
    {
        auto said = std::make_shared<Said>();
        ask([said](const QVariant &answer, const QString &error) { *said = {answer, error, true}; });
        [&] { QTRY_VERIFY_WITH_TIMEOUT(said->there, 20000); }();
        return *said;
    }
    QString add(const QVariantMap &contact)
    {
        const Said said = wait([&](auto done) { m_own.save(contact, done); });
        if (!said.error.isEmpty()) qWarning("%s", qUtf8Printable(said.error));
        return said.answer.toString();
    }
    QVariantMap get(const QString &id) { return wait([&](auto done) { m_own.get(id, done); }).answer.toMap(); }
    static QVariantMap phone(const QString &number, const QString &place = {}) { return {{"number", number}, {"place", place}}; }
    static QStringList names(const ContactsModel &model)
    {
        QStringList names;
        for (int i = 0; i < model.rowCount(); ++i) names.append(model.index(i).data(ContactsModel::NameRole).toString());
        return names;
    }
    static void touch(const char *name) { QFile file(name); QVERIFY(file.open(QIODevice::WriteOnly)); }
    static QImage picture(int width, int height)
    {
        QImage image(width, height, QImage::Format_RGB32);
        image.fill(Qt::red);
        QPainter(&image).fillRect(width / 4, 0, width / 2, height, Qt::blue);
        return image;
    }

private slots:
    void initTestCase() { QDir::setCurrent(QFileInfo(qEnvironmentVariable("CONTACTS_FOLDER")).path()); m_own.wantEntries(); m_own.setActive(true); }
    void cleanup()
    {
        QFile::remove("stranger");
        QFile::remove("reader");
        ContactsModel model;
        m_own.setActive(true);
        QTRY_COMPARE(m_own.status(), Contacts::Ready);
        const Said all = wait([&](auto done) { m_own.exportCards({}, done); });
        QVERIFY(all.error.isEmpty());
        model.setContacts(&m_own);
        QTRY_COMPARE(m_own.status(), Contacts::Ready);
        QTRY_COMPARE(model.rowCount(), all.answer.toByteArray().count("BEGIN:VCARD"));
        QStringList ids;
        for (int i = 0; i < model.rowCount(); ++i) ids.append(model.index(i).data(ContactsModel::IdRole).toString());
        if (!ids.isEmpty()) QVERIFY(wait([&](auto done) { m_own.remove(ids, done); }).error.isEmpty());
        QTRY_COMPARE(model.rowCount(), 0);
    }

    void order_data()
    {
        QTest::addColumn<QLocale::Language>("language");
        QTest::addColumn<QString>("names");
        QTest::addColumn<QString>("sections");
        QTest::newRow("English") << QLocale::English << "Ada B,Adam,adil,Al Z,Ala,Cem,Çem,Cen,Ilgaz,İpek,İris,Øyvind Z,Ozan,Şule,Suzan,Zoë,Zog,112,+90 5"
                                 << "A,A,A,A,A,C,C,C,I,I,I,O,O,S,S,Z,Z,#,#";
        QTest::newRow("Turkish") << QLocale::Turkish << "Cem,Çağrı,Gül,Ğ,Hale,Ilgaz,İpek,Ozan,Ömer,Suzan,Şule,Umut,Ümit,Wanda,Zoë"
                                 << "C,Ç,G,Ğ,H,I,İ,O,Ö,S,Ş,U,Ü,W,Z";
        QTest::newRow("Swedish") << QLocale::Swedish << "Anna,Zoe,Åke,Ärla,Örjan" << "A,Z,Å,Ä,Ö";
        QTest::newRow("German") << QLocale::German << "Anna,Ärla,Beat,Straßer,Strasser B" << "A,A,B,S,S";
        QTest::newRow("Russian") << QLocale::Russian << "Zoe,Анна,Ёлка,Жанна,Иван,Йозеф" << "Z,А,Е,Ж,И,Й";
        QTest::newRow("others") << QLocale::English << "(Ali),\"Bo\",...,42" << "A,B,#,#";
    }
    void order()
    {
        QFETCH(QLocale::Language, language);
        QFETCH(QString, names);
        QFETCH(QString, sections);
        const ContactsOrder order(language);
        const QStringList wanted = names.split(u',');
        QStringList sorted = wanted, found;
        std::sort(sorted.begin(), sorted.end());
        std::sort(sorted.begin(), sorted.end(), [&](const QString &one, const QString &other) { return order.key(one) < order.key(other); });
        for (const QString &name : sorted) found.append(order.section(name));
        QCOMPARE(sorted, wanted);
        QCOMPARE(found.join(u','), sections);
    }

    void wholeContact()
    {
        const QVariantMap wanted{{"first", "Ada"}, {"last", "Lovelace"}, {"position", "Head of engines"}, {"favorite", true},
            {"birthday", "1815-12-10"}, {"phones", QVariantList{phone("+44 20 7946 0001", "work"), phone("07700 900001")}},
            {"emails", QVariantList{QVariantMap{{"place", "home"}, {"address", "ada@example.org"}}}},
            {"addresses", QVariantList{QVariantMap{{"street", "12 St James's Square"}, {"city", "London"}}}}};
        const QString id = add(wanted);
        QVERIFY(!id.isEmpty());
        QVariantMap contact = get(id);
        QCOMPARE(contact.value("name").toString(), "Ada Lovelace");
        QCOMPARE(contact.value("position").toString(), "Head of engines");
        QCOMPARE(contact.value("phones").toList().size(), 2);
        QCOMPARE(contact.value("phones").toList().at(0).toMap().value("place").toString(), "work");
        QCOMPARE(contact.value("addresses").toList().at(0).toMap().value("city").toString(), "London");
        QCOMPARE(contact.value("websites").toList().size(), 0);
        QVERIFY(contact.value("favorite").toBool() && !contact.value("photo").toUrl().isValid());
        // All of it can go back with a change.
        contact.insert("last", "King");
        contact.insert("phones", QVariantList{phone("07700 900001")});
        QCOMPARE(add(contact), id);
        QCOMPARE(get(id).value("name").toString(), "Ada King");
        QCOMPARE(get(id).value("phones").toList().size(), 1);
        QCOMPARE(get(id).value("birthday").toString(), "1815-12-10");
        const Said nothing = wait([&](auto done) { m_own.save({{"company", ""}}, done); });
        QVERIFY(nothing.error.contains("needs a name"));
        QVERIFY(!wait([&](auto done) { m_own.get("999999", done); }).error.isEmpty());
    }

    void list()
    {
        ContactsModel model, favorites;
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
        favorites.setFavorites(true);
        model.setContacts(&m_own);
        favorites.setContacts(&m_own);
        const QString zoe = add({{"first", "Zoe"}, {"phones", QVariantList{phone("+90 (532) 111 22 33")}}});
        add({{"first", "Çağrı"}, {"last", "Öz"}, {"company", "Deniz A.Ş."}});
        add({{"first", "Bob"}, {"favorite", true}, {"emails", QVariantList{QVariantMap{{"address", "robert.b@example.org"}}}}});
        QTRY_COMPARE(names(model), (QStringList{"Bob", "Çağrı Öz", "Zoe"}));
        QTRY_COMPARE(names(favorites), QStringList{"Bob"});
        QCOMPARE(model.index(1).data(ContactsModel::SectionRole).toString(), "C");
        // One that gets another name only moves.
        QSignalSpy reset(&model, &QAbstractItemModel::modelReset), moved(&model, &QAbstractItemModel::rowsMoved), count(&model, &ContactsModel::countChanged);
        add({{"id", zoe}, {"first", "Aaron"}, {"favorite", true}});
        QTRY_COMPARE(names(model), (QStringList{"Aaron", "Bob", "Çağrı Öz"}));
        QCOMPARE(moved.size(), 1);
        QCOMPARE(model.rowOf(zoe), 0);
        QTRY_COMPARE(names(favorites), (QStringList{"Aaron", "Bob"}));
        const auto search = [&](const QString &text) { model.setSearch(text); return names(model).join(u','); };
        QCOMPARE(search("cagri"), "Çağrı Öz");
        QCOMPARE(search("ÖZ ÇA"), "Çağrı Öz");
        QCOMPARE(search("deniz"), "Çağrı Öz");
        QCOMPARE(search("a.ş"), "Çağrı Öz");
        QCOMPARE(search("ROB"), "Bob");
        QCOMPARE(search("example"), "Bob");
        QCOMPARE(search("ob"), "");
        QCOMPARE(search("532 111"), "Aaron");
        QCOMPARE(search("0532-111"), "Aaron");
        QCOMPARE(search("999"), "");
        QCOMPARE(search(""), "Aaron,Bob,Çağrı Öz");
        QVERIFY(reset.size() > 0 && count.size() > 0);
    }

    void photos()
    {
        const QString id = add({{"first", "Ada"}});
        QTemporaryDir folder;
        QVERIFY(picture(1600, 800).save(folder.filePath("one.png")));
        QSignalSpy changed(&m_own, &Contacts::changed);
        // The address of a file, its name, what is in it, and a picture
        QByteArray bytes;
        QBuffer buffer(&bytes);
        QVERIFY(buffer.open(QIODevice::WriteOnly) && picture(64, 64).save(&buffer, "PNG"));
        QString last;
        for (const QVariant &source : QVariantList{QUrl::fromLocalFile(folder.filePath("one.png")), folder.filePath("one.png"), bytes, picture(1600, 800)}) {
            QCOMPARE(wait([&](auto done) { m_own.setPhoto(id, source, done); }).error, "");
            // Every photo has a name of its own.
            QTRY_VERIFY(m_own.entries().value(0).photo != last);
            last = m_own.entries().value(0).photo;
        }
        QTRY_VERIFY(changed.size() >= 4);
        QVERIFY(!wait([&](auto done) { m_own.setPhoto(id, QByteArray("hello"), done); }).error.isEmpty());
        QVERIFY(!wait([&](auto done) { m_own.setPhoto(id, QUrl("file:///nothing"), done); }).error.isEmpty());
        QImage found;
        m_own.photo(id, QSize(100, 100), [&](const QImage &image) { found = image; });
        QTRY_COMPARE(found.size(), QSize(100, 100));
        // The middle of the picture, without the red on both sides
        QVERIFY(qBlue(found.pixel(5, 50)) > 200 && qRed(found.pixel(5, 50)) < 60 && qBlue(found.pixel(95, 50)) > 200);
        m_own.photo(id, QSize(), [&](const QImage &image) { found = image; });
        QTRY_COMPARE(found.size(), QSize(800, 800));
        QVERIFY(wait([&](auto done) { m_own.removePhoto(id, done); }).error.isEmpty());
        bool asked = false;
        m_own.photo(id, QSize(), [&](const QImage &image) { found = image; asked = true; });
        QTRY_VERIFY(asked && found.isNull());
    }

    void numbers()
    {
        const QString id = add({{"first", "Ada"}, {"phones", QVariantList{phone("+90 532 111 22 33")}}});
        const Said said = wait([&](auto done) { m_own.match({"05321112233", "112", ""}, done); });
        QCOMPARE(said.answer.toList().size(), 3);
        QCOMPARE(said.answer.toList().at(0).toMap().value("id").toString(), id);
        QCOMPARE(said.answer.toList().at(0).toMap().value("name").toString(), "Ada");
        QVERIFY(said.answer.toList().at(1).toMap().isEmpty() && said.answer.toList().at(2).toMap().isEmpty());
    }

    void cards()
    {
        const QString id = add({{"first", "Ada"}, {"phones", QVariantList{phone("112")}}});
        add({{"first", "Bob"}});
        const QByteArray one = wait([&](auto done) { m_own.exportCards({id}, done); }).answer.toByteArray();
        QVERIFY(one.startsWith("BEGIN:VCARD") && one.contains("112") && !one.contains("Bob"));
        QVariantMap said = wait([&](auto done) { m_own.importCards(one, done); }).answer.toMap();
        QCOMPARE(said.value("added").toInt(), 0);
        QCOMPARE(said.value("known").toInt(), 1);
        said = wait([&](auto done) { m_own.importCards("BEGIN:VCARD\r\nVERSION:3.0\r\nN:Öz;Çağrı\r\nFN:Çağrı Öz\r\nEND:VCARD\r\n", done); }).answer.toMap();
        QCOMPARE(said.value("added").toInt(), 1);
        QVERIFY(!wait([&](auto done) { m_own.importCards("hello", done); }).error.isEmpty());
    }

    void access()
    {
        const QString id = add({{"first", "Ada"}});
        touch("stranger");
        Contacts contacts;
        ContactsModel model;
        model.setContacts(&contacts);
        QCOMPARE(contacts.status(), Contacts::Off);
        contacts.setActive(true);
        QCOMPARE(contacts.status(), Contacts::Loading);
        QTRY_COMPARE(contacts.status(), Contacts::NoAccess);
        QCOMPARE(model.rowCount(), 0);
        QVERIFY(!wait([&](auto done) { contacts.get(id, done); }).error.isEmpty());
        QFile::remove("stranger");
        touch("reader");
        contacts.setActive(false);
        contacts.setActive(true);
        QTRY_COMPARE(contacts.status(), Contacts::Ready);
        QVERIFY(!contacts.canEdit());
        QCOMPARE(names(model), QStringList{"Ada"});
        QVERIFY(!wait([&](auto done) { contacts.save({{"first", "Eve"}}, done); }).error.isEmpty());
        // Whoever may only see them doesn't lose that by wanting more.
        contacts.setEditing(true);
        QTRY_COMPARE(contacts.status(), Contacts::Ready);
        QVERIFY(!contacts.canEdit());
        // Without the permission, nothing stays in the application.
        QFile::remove("reader");
        touch("stranger");
        contacts.setActive(false);
        QCOMPARE(model.rowCount(), 1);
        contacts.setActive(true);
        QTRY_COMPARE(contacts.status(), Contacts::NoAccess);
        QCOMPARE(model.rowCount(), 0);
        QFile::remove("stranger");
        contacts.setActive(false);
        contacts.setActive(true);
        QTRY_VERIFY(contacts.canEdit());
    }
    void askingLater()
    {
        touch("stranger");
        Contacts contacts;
        contacts.setMayAsk(false);
        contacts.setActive(true);
        QTRY_COMPARE(contacts.status(), Contacts::NoAccess);
        QCOMPARE(contacts.property("questions").toInt(), 0);
        contacts.setMayAsk(true);
        QCOMPARE(contacts.status(), Contacts::Loading);
        QTRY_COMPARE(contacts.status(), Contacts::NoAccess);
        QCOMPARE(contacts.property("questions").toInt(), 1);
        QFile::remove("stranger");
        // Nobody is asked for what is allowed already, or while the contacts are off.
        touch("reader");
        contacts.setActive(false);
        contacts.setMayAsk(false);
        contacts.setMayAsk(true);
        QCOMPARE(contacts.status(), Contacts::Off);
        contacts.setActive(true);
        QTRY_COMPARE(contacts.status(), Contacts::Ready);
        QCOMPARE(contacts.property("questions").toInt(), 1);
        // The wish to change them is a question of its own.
        contacts.setMayAsk(false);
        contacts.setEditing(true);
        QTRY_COMPARE(contacts.status(), Contacts::Ready);
        QCOMPARE(contacts.property("questions").toInt(), 1);
        contacts.setMayAsk(true);
        QTRY_COMPARE(contacts.property("questions").toInt(), 2);
        QTRY_COMPARE(contacts.status(), Contacts::Ready);
        QVERIFY(!contacts.canEdit());
    }

    void fromQml()
    {
        QQmlEngine engine;
        qmlRegisterType<Contacts>("Test", 1, 0, "Contacts");
        qmlRegisterType<ContactsModel>("Test", 1, 0, "ContactsModel");
        QQmlComponent component(&engine);
        component.setData(R"(
            import QtQuick
            import Test
            Item {
                id: root
                property string name
                property string place
                property string error: "none"
                property int ready: 0
                property int shown: list.count
                property alias contacts: contacts
                width: 200; height: 200
                Contacts { id: contacts; active: true }
                ContactsModel { id: people; contacts: contacts }
                ListView {
                    id: list
                    anchors.fill: parent
                    model: people
                    delegate: Image {
                        required property string contactId
                        required property url photo
                        width: 50; height: 50
                        sourceSize: Qt.size(50, 50)
                        source: photo
                        onStatusChanged: if (status === Image.Ready) ++root.ready
                    }
                }
                function begin(picture) {
                    contacts.save({first: "Ada", last: "King", phones: [{place: "work", number: "112"}]}, (id, error) => {
                        contacts.setPhoto(id, picture, () => contacts.get(id, contact => {
                            root.name = contact.name
                            root.place = contact.phones[0].place
                        }))
                    })
                    contacts.save({nothing: "x"}, (id, error) => root.error = error)
                }
            })", QUrl("test.qml"));
        QScopedPointer<QObject> root(component.create());
        QVERIFY2(root, qPrintable(component.errorString()));
        QTemporaryDir folder;
        QVERIFY(picture(300, 300).save(folder.filePath("one.png")));
        QMetaObject::invokeMethod(root.get(), "begin", Q_ARG(QVariant, QUrl::fromLocalFile(folder.filePath("one.png"))));
        QTRY_COMPARE(root->property("name").toString(), "Ada King");
        QCOMPARE(root->property("place").toString(), "work");
        QVERIFY(root->property("error").toString().contains("nothing"));
        QTRY_COMPARE(root->property("shown").toInt(), 1);
        QTRY_COMPARE(root->property("ready").toInt(), 1);
    }

    // The engine still asks for photos while everything is being put away.
    void quickEnd()
    {
        QStringList ids;
        for (int i = 0; i < 12; ++i) {
            ids.append(add({{"first", QString("No%1").arg(i)}}));
            QCOMPARE(wait([&](auto done) { m_own.setPhoto(ids.last(), picture(300, 300), done); }).error, "");
        }
        for (int i = 0; i < 20; ++i) {
            QQmlEngine engine;
            auto contacts = std::make_unique<Contacts>();
            QQmlEngine::setContextForObject(contacts.get(), engine.rootContext());
            ContactsModel model;
            model.setContacts(contacts.get());
            contacts->setActive(true);
            QTRY_COMPARE(model.rowCount(), 12);
            QList<QObject *> pictures;
            for (int k = 0; k < 12; ++k) {
                QQmlComponent component(&engine);
                component.setData("import QtQuick; Image { property url from; source: from; asynchronous: true }", QUrl());
                pictures.append(component.create());
                pictures.last()->setProperty("from", model.index(k).data(ContactsModel::PhotoRole));
            }
            QTest::qWait(i);
            if (i % 2) qDeleteAll(pictures);
            contacts.reset();
            if (!(i % 2)) qDeleteAll(pictures);
        }
    }

    void serviceComesBack()
    {
        add({{"first", "Ada"}});
        Contacts before, after;
        ContactsModel model;
        before.setActive(true);
        QTRY_COMPARE(before.status(), Contacts::Ready);
        // test-contacts.sh starts it again after a moment.
        QFile file("daemon.pid");
        QVERIFY(file.open(QIODevice::ReadOnly));
        QCOMPARE(kill(file.readAll().trimmed().toInt(), SIGKILL), 0);
        QVERIFY(!wait([&](auto done) { before.get("1", done); }).error.isEmpty());
        model.setContacts(&after);
        after.setActive(true);
        QTRY_COMPARE(after.status(), Contacts::Unavailable);
        QVERIFY(!after.error().isEmpty());
        QTRY_COMPARE(after.status(), Contacts::Ready);
        QCOMPARE(names(model), QStringList{"Ada"});
    }
};

QTEST_MAIN(ContactsTest)
#include "tst_contacts.moc"
