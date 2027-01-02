#pragma once

#include <QImage>
#include <QJSValue>
#include <QObject>
#include <QPointer>
#include <QSet>
#include <QStringList>
#include <QUrl>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>
#include <functional>
#include <memory>

class QQmlEngine;
namespace OpenWave { class PermissionClient; }

// One contact, as far as a list needs it
struct ContactEntry
{
    QString id, name, first, last, nickname, company, book, photo;
    QStringList numbers, addresses;
    bool favorite = false;
    // Its letter in the alphabet, its place, and what a search looks at
    QString section, order, words;
    QStringList digits;
    bool operator==(const ContactEntry &other) const;
};

// The contacts of the phone, from OpenWave's contacts service. It asks for the permission "contacts.read" when it is turned on
// for the first time, or for "contacts.write" if the application wants to change contacts. The application has to name them in
// its Application.toml.
class Contacts : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged)
    // Whether the application also wants to change contacts
    Q_PROPERTY(bool editing READ editing WRITE setEditing NOTIFY editingChanged)
    // Whether the user may be asked now. Without it, the contacts are only there if the user has said yes before.
    Q_PROPERTY(bool mayAsk READ mayAsk WRITE setMayAsk NOTIFY mayAskChanged)
    Q_PROPERTY(Status status READ status NOTIFY statusChanged)
    Q_PROPERTY(QString error READ error NOTIFY statusChanged)
    Q_PROPERTY(bool canEdit READ canEdit NOTIFY statusChanged)
    // Each has id and name. The one on the phone itself has no name.
    Q_PROPERTY(QVariantList books READ books NOTIFY booksChanged)

public:
    enum Status { Off, Loading, Ready, NoAccess, Unavailable };
    Q_ENUM(Status)

    explicit Contacts(QObject *parent = nullptr);
    ~Contacts() override;

    bool active() const { return m_active; }
    void setActive(bool active);
    bool editing() const { return m_editing; }
    void setEditing(bool editing);
    bool mayAsk() const { return m_mayAsk; }
    void setMayAsk(bool mayAsk);
    Status status() const { return m_status; }
    QString error() const { return m_error; }
    bool canEdit() const { return m_status == Ready && m_mayWrite; }
    QVariantList books() const { return m_books; }

    // All contacts in the order of the alphabet. They are only loaded when somebody wants them, as ContactsModel does.
    void wantEntries();
    const QList<ContactEntry> &entries() const { return m_entries; }

    // error is empty when it worked. The functions for QML below call theirs with the same two arguments.
    using Done = std::function<void(const QVariant &answer, const QString &error)>;
    void get(const QString &id, Done done);
    void save(const QVariantMap &contact, Done done);
    void remove(const QStringList &ids, Done done);
    void setPhoto(const QString &id, const QVariant &picture, Done done);
    void removePhoto(const QString &id, Done done);
    void match(const QStringList &numbers, Done done);
    void importCards(const QByteArray &cards, Done done);
    void exportCards(const QStringList &ids, Done done);
    // A photo that fills this size, or a null picture
    void photo(const QString &id, const QSize &size, std::function<void(const QImage &)> done);

    // All of a contact
    Q_INVOKABLE void get(const QString &id, const QJSValue &done) { get(id, called(done)); }
    // Changes the fields that are in contact, or makes a new one if there is no id. Answers with the id.
    Q_INVOKABLE void save(const QVariantMap &contact, const QJSValue &done = {}) { save(contact, called(done)); }
    Q_INVOKABLE void remove(const QStringList &ids, const QJSValue &done = {}) { remove(ids, called(done)); }
    // picture is the address of a file, what is in it, or a QImage. The middle of it is used.
    Q_INVOKABLE void setPhoto(const QString &id, const QVariant &picture, const QJSValue &done = {}) { setPhoto(id, picture, called(done)); }
    Q_INVOKABLE void removePhoto(const QString &id, const QJSValue &done = {}) { removePhoto(id, called(done)); }
    // Whose numbers these are: a list with {id, name, photo} for each number, empty where nobody has it
    Q_INVOKABLE void match(const QStringList &numbers, const QJSValue &done) { match(numbers, called(done)); }
    // vCards. Answers with {added, known}: contacts that are there already aren't added again.
    Q_INVOKABLE void importCards(const QByteArray &cards, const QJSValue &done = {}) { importCards(cards, called(done)); }
    // No ids mean all contacts. Answers with a QByteArray.
    Q_INVOKABLE void exportCards(const QStringList &ids, const QJSValue &done) { exportCards(ids, called(done)); }

    Q_INVOKABLE QString bookName(const QString &id) const;
    // For an Image
    QUrl photoUrl(const QString &id, const QString &photo) const;

signals:
    void activeChanged();
    void editingChanged();
    void mayAskChanged();
    void statusChanged();
    void booksChanged();
    void entriesChanged();
    // Something is different. What match() and get() have answered may be out of date.
    void changed();

private:
    struct Link;
    class Photos;
    class PhotoAnswer;
    friend struct Link;
    Done called(const QJSValue &done);
    void setStatus(Status status, const QString &error = {});
    void refuse(const QString &error = {});
    void start();
    void askUser();
    void load();
    void noticed(bool started);
    QVariant readable(QVariantMap contact) const;

    std::unique_ptr<OpenWave::PermissionClient> m_permissions;
    std::shared_ptr<Link> m_link;
    mutable QPointer<QQmlEngine> m_engine;
    mutable QString m_photos;
    QList<ContactEntry> m_entries;
    QVariantList m_books;
    QSet<QString> m_refused;
    QString m_error;
    Status m_status = Off;
    int m_turn = 0;
    bool m_active = false, m_editing = false, m_mayAsk = true, m_wanted = false, m_mayRead = false, m_mayWrite = false;
    bool m_asking = false, m_loading = false, m_again = false;
};
