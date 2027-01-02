#include "Contacts.h"
#include "ContactsOrder.h"
#include "PermissionClient.h"
#include <QBuffer>
#include <QCoreApplication>
#include <QFile>
#include <QImageReader>
#include <QPainter>
#include <QQmlEngine>
#include <QQuickAsyncImageProvider>
#include <QThreadPool>
#include <atomic>
#include <mutex>
#include <thread>
#undef signals
#include "OpenWaveIdentity.h"
#include <gio/gio.h>
#include <gio/gunixfdlist.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

namespace {
constexpr auto service = "org.openwave.Contacts", path = "/org/openwave/Contacts", interface = "org.openwave.Contacts1";
constexpr int LargestPhoto = 1024, LongWait = 120000;

// The fields of a contact that are lists, and the names of what is in each row
struct Rows { const char *name, *type; QStringList cells; };
const QList<Rows> &rows()
{
    static const QList<Rows> all{{"phones", "a(sss)", {"place", "kind", "number"}}, {"emails", "a(ss)", {"place", "address"}},
        {"websites", "a(ss)", {"place", "address"}},
        {"addresses", "a(ssssss)", {"place", "street", "postcode", "city", "region", "country"}}};
    return all;
}

QString textOf(GVariant *value) { return QString::fromUtf8(g_variant_get_string(value, nullptr)); }

QVariantMap mapOf(GVariant *fields)
{
    QVariantMap map;
    GVariantIter iterator;
    const char *key;
    GVariant *value;
    g_variant_iter_init(&iterator, fields);
    while (g_variant_iter_next(&iterator, "{&sv}", &key, &value)) {
        const QString name = QString::fromUtf8(key);
        if (g_variant_is_of_type(value, G_VARIANT_TYPE_STRING)) map.insert(name, textOf(value));
        else if (g_variant_is_of_type(value, G_VARIANT_TYPE_BOOLEAN)) map.insert(name, bool(g_variant_get_boolean(value)));
        else if (g_variant_is_of_type(value, G_VARIANT_TYPE_STRING_ARRAY)) {
            QStringList list;
            for (gsize i = 0; i < g_variant_n_children(value); ++i) {
                GVariant *child = g_variant_get_child_value(value, i);
                list.append(textOf(child));
                g_variant_unref(child);
            }
            map.insert(name, list);
        }
        g_variant_unref(value);
    }
    return map;
}

// Like mapOf, and the lists have the names of their fields
QVariantMap wholeOf(GVariant *fields)
{
    QVariantMap map = mapOf(fields);
    for (const Rows &kind : rows()) {
        QVariantList list;
        if (GVariant *value = g_variant_lookup_value(fields, kind.name, G_VARIANT_TYPE(kind.type))) {
            for (gsize i = 0; i < g_variant_n_children(value); ++i) {
                GVariant *row = g_variant_get_child_value(value, i);
                QVariantMap one;
                for (gsize k = 0; k < g_variant_n_children(row); ++k) {
                    GVariant *cell = g_variant_get_child_value(row, k);
                    one.insert(kind.cells.at(k), textOf(cell));
                    g_variant_unref(cell);
                }
                list.append(one);
                g_variant_unref(row);
            }
            g_variant_unref(value);
        }
        map.insert(QLatin1String(kind.name), list);
    }
    return map;
}

// Values from QML may still be values of its engine.
QVariant plainValue(const QVariant &value)
{
    return value.userType() == qMetaTypeId<QJSValue>() ? value.value<QJSValue>().toVariant() : value;
}

GVariant *fieldsOf(const QVariantMap &contact)
{
    GVariantBuilder fields;
    g_variant_builder_init(&fields, G_VARIANT_TYPE("a{sv}"));
    for (auto it = contact.cbegin(); it != contact.cend(); ++it) {
        // These come from the service, and nobody can change them.
        if (QStringList{"name", "book", "photo"}.contains(it.key())) continue;
        const QByteArray key = it.key().toUtf8();
        const QVariant value = plainValue(it.value());
        const auto kind = std::find_if(rows().begin(), rows().end(), [&](const Rows &one) { return key == one.name; });
        if (kind != rows().end()) {
            GVariantBuilder list;
            g_variant_builder_init(&list, G_VARIANT_TYPE(kind->type));
            for (const QVariant &row : value.toList()) {
                const QVariantMap map = plainValue(row).toMap();
                g_variant_builder_open(&list, g_variant_type_element(G_VARIANT_TYPE(kind->type)));
                for (const QString &cell : kind->cells) g_variant_builder_add(&list, "s", plainValue(map.value(cell)).toString().toUtf8().constData());
                g_variant_builder_close(&list);
            }
            g_variant_builder_add(&fields, "{sv}", key.constData(), g_variant_builder_end(&list));
        } else if (key == "favorite") {
            g_variant_builder_add(&fields, "{sv}", key.constData(), g_variant_new_boolean(value.toBool()));
        } else {
            g_variant_builder_add(&fields, "{sv}", key.constData(), g_variant_new_string(value.toString().toUtf8().constData()));
        }
    }
    return g_variant_builder_end(&fields);
}

GVariant *listOf(const QStringList &texts)
{
    GVariantBuilder list;
    g_variant_builder_init(&list, G_VARIANT_TYPE("as"));
    for (const QString &text : texts) g_variant_builder_add(&list, "s", text.toUtf8().constData());
    return g_variant_builder_end(&list);
}

ContactEntry entryOf(const QVariantMap &map, const ContactsOrder &order)
{
    const auto text = [&](const char *name) { return map.value(QLatin1String(name)).toString(); };
    ContactEntry entry{text("id"), text("name"), text("first"), text("last"), text("nickname"), text("company"), text("book"), text("photo"),
        map.value(QStringLiteral("numbers")).toStringList(), map.value(QStringLiteral("addresses")).toStringList(),
        map.value(QStringLiteral("favorite")).toBool(), {}, {}, {}, {}};
    entry.section = order.section(entry.name);
    entry.order = order.key(entry.name);
    QStringList words{entry.name, entry.nickname, entry.company, entry.first, entry.last};
    // Both an address and its parts can be looked for.
    for (const QString &address : std::as_const(entry.addresses)) words << address << QString(address).replace(u'@', u' ').replace(u'.', u' ');
    entry.words = u' ' + ContactsOrder::plain(words.join(u' ')).simplified();
    for (const QString &number : std::as_const(entry.numbers)) {
        QString digits;
        for (const QChar sign : number)
            if (sign.isDigit()) digits += QChar(u'0' + sign.digitValue());
        entry.digits.append(digits);
    }
    return entry;
}

// Takes the descriptor
QByteArray contentOf(int file)
{
    QFile source;
    if (file < 0) return {};
    if (!source.open(file, QIODevice::ReadOnly, QFileDevice::AutoCloseHandle)) { close(file); return {}; }
    return source.readAll();
}

// As small as possible, as long as it fills this size
QImage pictureOf(QIODevice *source, const QSize &wanted)
{
    QImageReader reader(source);
    reader.setAutoTransform(true);
    reader.setDecideFormatFromContent(true);
    const QSize whole = reader.size();
    if (!whole.isEmpty() && !wanted.isEmpty()) {
        const QSize other = reader.transformation() & QImageIOHandler::TransformationRotate90 ? wanted.transposed() : wanted;
        const QSize fitting = whole.scaled(other, Qt::KeepAspectRatioByExpanding);
        if (fitting.width() < whole.width()) reader.setScaledSize(fitting);
    }
    return reader.read();
}

// The middle of the picture as a JPEG
QByteArray photoOf(const QVariant &value)
{
    QImage picture;
    const QSize most(LargestPhoto, LargestPhoto);
    if (value.userType() == QMetaType::QImage) picture = value.value<QImage>();
    else if (value.userType() == QMetaType::QByteArray) {
        QByteArray bytes = value.toByteArray();
        QBuffer buffer(&bytes);
        if (buffer.open(QIODevice::ReadOnly)) picture = pictureOf(&buffer, most);
    } else {
        const QUrl url = value.toUrl();
        QFile file(url.isLocalFile() ? url.toLocalFile() : value.toString());
        if (file.open(QIODevice::ReadOnly)) picture = pictureOf(&file, most);
    }
    if (picture.isNull()) return {};
    const int side = qMin(picture.width(), picture.height()), size = qMin(side, LargestPhoto);
    QImage photo(size, size, QImage::Format_RGB32);
    photo.fill(Qt::white);
    QPainter painter(&photo);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.drawImage(photo.rect(), picture, QRect((picture.width() - side) / 2, (picture.height() - side) / 2, side, side));
    painter.end();
    QByteArray jpeg;
    QBuffer buffer(&jpeg);
    return buffer.open(QIODevice::WriteOnly) && photo.save(&buffer, "JPEG", 88) ? jpeg : QByteArray();
}

// A list of one file for a question, or null
GUnixFDList *filesWith(const QByteArray &bytes)
{
    const int file = memfd_create("contacts", MFD_CLOEXEC);
    qsizetype done = 0;
    for (ssize_t count; file >= 0 && done < bytes.size() && (count = write(file, bytes.constData() + done, size_t(bytes.size() - done))) > 0;) done += count;
    GUnixFDList *files = file >= 0 && done == bytes.size() ? g_unix_fd_list_new() : nullptr;
    if (files) g_unix_fd_list_append(files, file, nullptr);
    if (file >= 0) close(file);
    return files;
}

// What the service has said to one question. The descriptor belongs to whoever reads it.
struct Answer {
    GVariant *value = nullptr;
    int file = -1;
    QString name, message;
    Answer() = default;
    Answer(Answer &&other) noexcept { *this = std::move(other); }
    Answer &operator=(Answer &&other) noexcept
    {
        std::swap(value, other.value);
        std::swap(file, other.file);
        std::swap(name, other.name);
        std::swap(message, other.message);
        return *this;
    }
    ~Answer()
    {
        if (value) g_variant_unref(value);
        if (file >= 0) close(file);
    }
    explicit operator bool() const { return value; }
    bool refused() const { return name.endsWith(QLatin1String(".NoAccess")); }
};
}

bool ContactEntry::operator==(const ContactEntry &other) const
{
    return id == other.id && name == other.name && first == other.first && last == other.last && nickname == other.nickname
        && company == other.company && book == other.book && photo == other.photo && numbers == other.numbers
        && addresses == other.addresses && favorite == other.favorite;
}

// The connection to the service has a thread of its own, where every question waits for its answer.
struct Contacts::Link {
    Contacts *contacts;
    GMainContext *context = g_main_context_new();
    GMainLoop *loop = g_main_loop_new(context, false);
    GDBusConnection *bus = nullptr;
    GCancellable *cancel = g_cancellable_new();
    std::atomic<bool> over = false;
    std::thread thread;

    explicit Link(Contacts *object) : contacts(object), thread([this] { run(); }) {}
    ~Link()
    {
        stop();
        g_object_unref(cancel);
        g_main_loop_unref(loop);
        g_main_context_unref(context);
    }
    // After this, nobody hears from it any more. Photos that are still wanted are empty.
    void stop()
    {
        if (!thread.joinable()) return;
        over = true;
        g_cancellable_cancel(cancel);
        attach(new std::function<void()>([this] { g_main_loop_quit(loop); }));
        thread.join();
    }
    void run()
    {
        g_main_context_push_thread_default(context);
        if (char *address = g_dbus_address_get_for_bus_sync(G_BUS_TYPE_SYSTEM, nullptr, nullptr)) {
            bus = g_dbus_connection_new_for_address_sync(address, GDBusConnectionFlags(G_DBUS_CONNECTION_FLAGS_AUTHENTICATION_CLIENT
                | G_DBUS_CONNECTION_FLAGS_MESSAGE_BUS_CONNECTION), nullptr, cancel, nullptr);
            g_free(address);
        }
        if (bus) {
            g_dbus_connection_set_exit_on_close(bus, false);
            const auto changed = [](GDBusConnection *, const char *, const char *, const char *, const char *, GVariant *, gpointer data) {
                Contacts *contacts = static_cast<Link *>(data)->contacts;
                QMetaObject::invokeMethod(contacts, [contacts] { contacts->noticed(false); }, Qt::QueuedConnection);
            };
            const auto owner = [](GDBusConnection *, const char *, const char *, const char *, const char *, GVariant *names, gpointer data) {
                Contacts *contacts = static_cast<Link *>(data)->contacts;
                const char *now;
                g_variant_get(names, "(&s&s&s)", nullptr, nullptr, &now);
                if (*now) QMetaObject::invokeMethod(contacts, [contacts] { contacts->noticed(true); }, Qt::QueuedConnection);
            };
            g_dbus_connection_signal_subscribe(bus, service, interface, "Changed", path, nullptr, G_DBUS_SIGNAL_FLAGS_NONE, changed, this, nullptr);
            g_dbus_connection_signal_subscribe(bus, "org.freedesktop.DBus", "org.freedesktop.DBus", "NameOwnerChanged", "/org/freedesktop/DBus",
                service, G_DBUS_SIGNAL_FLAGS_NONE, owner, this, nullptr);
        }
        g_main_loop_run(loop);
        if (bus) {
            g_dbus_connection_close_sync(bus, nullptr, nullptr);
            g_object_unref(bus);
        }
        g_main_context_pop_thread_default(context);
    }
    void attach(std::function<void()> *work)
    {
        GSource *source = g_idle_source_new();
        g_source_set_priority(source, G_PRIORITY_DEFAULT);
        g_source_set_callback(source, [](gpointer data) -> gboolean { (*static_cast<std::function<void()> *>(data))(); return G_SOURCE_REMOVE; },
            work, [](gpointer data) { delete static_cast<std::function<void()> *>(data); });
        g_source_attach(source, context);
        g_source_unref(source);
    }
    void post(std::function<void()> work)
    {
        if (!over) attach(new std::function<void()>(std::move(work)));
    }
    // Only in the link's thread. Takes both the arguments and the files.
    Answer ask(const char *method, GVariant *arguments = nullptr, GUnixFDList *files = nullptr, int wait = 10000)
    {
        Answer answer;
        GError *error = nullptr;
        GUnixFDList *back = nullptr;
        if (arguments) g_variant_ref_sink(arguments);
#ifdef OPENWAVE_CONTACTS_TESTING
        char *owner = bus ? g_strdup(service) : nullptr;
#else
        char *owner = bus ? openwave_session_service_owner(bus, service, "/run/openwave/contactsd.pid", &error) : nullptr;
#endif
        if (owner) answer.value = g_dbus_connection_call_with_unix_fd_list_sync(bus, owner, path, interface, method, arguments, nullptr,
            G_DBUS_CALL_FLAGS_NONE, wait, files, &back, cancel, &error);
        if (arguments) g_variant_unref(arguments);
        if (files) g_object_unref(files);
        g_free(owner);
        if (!answer.value) {
            char *remote = error ? g_dbus_error_get_remote_error(error) : nullptr;
            if (remote) g_dbus_error_strip_remote_error(error);
            answer.name = QString::fromUtf8(remote);
            answer.message = error ? QString::fromUtf8(error->message) : QStringLiteral("The contacts service is unavailable");
            g_free(remote);
            g_clear_error(&error);
        } else if (back && g_unix_fd_list_get_length(back) == 1) {
            answer.file = g_unix_fd_list_get(back, 0, nullptr);
        }
        if (back) g_object_unref(back);
        return answer;
    }
    // Runs in the thread of the contacts object
    void back(std::function<void(Contacts *)> work)
    {
        QMetaObject::invokeMethod(contacts, [contacts = contacts, work = std::move(work)] { work(contacts); }, Qt::QueuedConnection);
    }
    // One question, and what is to become of its answer
    void question(const char *method, GVariant *arguments, const Done &done, std::function<QVariant(Answer &)> read = {}, int wait = 10000)
    {
        if (arguments) g_variant_ref_sink(arguments);
        post([this, method, arguments, done, read = std::move(read), wait] {
            Answer answer = ask(method, arguments, nullptr, wait);
            if (arguments) g_variant_unref(arguments);
            finish(answer, done, read);
        });
    }
    void finish(Answer &answer, const Done &done, const std::function<QVariant(Answer &)> &read)
    {
        const QVariant value = answer && read ? read(answer) : QVariant();
        back([done, value, message = answer ? QString() : answer.message](Contacts *) { if (done) done(value, message); });
    }
};

// Photos for the engine's pictures: image://openwave-contacts-1/ID/PHOTO. The engine asks in a thread of its own.
class Contacts::PhotoAnswer : public QQuickImageResponse
{
public:
    // The answer as others see it. It may be gone before they are done.
    struct Place {
        std::mutex lock;
        PhotoAnswer *answer;
        void put(const QImage &image)
        {
            const std::lock_guard guard(lock);
            if (PhotoAnswer *to = std::exchange(answer, nullptr))
                QMetaObject::invokeMethod(to, [to, image] { to->m_image = image; emit to->finished(); }, Qt::QueuedConnection);
        }
    };
    // Whoever lets go of this last has given an answer, be it an empty one.
    struct Duty {
        std::shared_ptr<Place> place;
        ~Duty() { place->put({}); }
    };
    PhotoAnswer() : m_place(std::make_shared<Place>()) { m_place->answer = this; }
    ~PhotoAnswer() override
    {
        const std::lock_guard guard(m_place->lock);
        m_place->answer = nullptr;
    }
    std::shared_ptr<Duty> duty() { return std::shared_ptr<Duty>(new Duty{m_place}); }
    QQuickTextureFactory *textureFactory() const override { return QQuickTextureFactory::textureFactoryForImage(m_image); }
    QString errorString() const override { return m_image.isNull() ? QStringLiteral("There is no such photo") : QString(); }

private:
    std::shared_ptr<Place> m_place;
    QImage m_image;
};

namespace {
template<typename Link>
void fetchPhoto(Link *link, const QString &id, const QSize &size, std::function<void(const QImage &)> done)
{
    link->post([link, id, size, done = std::move(done)] {
        Answer answer = link->ask("GetPhoto", g_variant_new("(s)", id.toUtf8().constData()));
        const int file = std::exchange(answer.file, -1);
        if (file < 0) { done({}); return; }
        QThreadPool::globalInstance()->start([file, size, done] {
            QByteArray bytes = contentOf(file);
            QBuffer buffer(&bytes);
            done(buffer.open(QIODevice::ReadOnly) ? pictureOf(&buffer, size) : QImage());
        });
    });
}
}

class Contacts::Photos : public QQuickAsyncImageProvider
{
public:
    explicit Photos(std::shared_ptr<Link> link) : m_link(std::move(link)) {}
    QQuickImageResponse *requestImageResponse(const QString &name, const QSize &size) override
    {
        auto *answer = new PhotoAnswer;
        fetchPhoto(m_link.get(), QUrl::fromPercentEncoding(name.section(u'/', 0, 0).toUtf8()), size,
            [duty = answer->duty()](const QImage &image) { duty->place->put(image); });
        return answer;
    }

private:
    std::shared_ptr<Link> m_link;
};

Contacts::Contacts(QObject *parent) : QObject(parent), m_permissions(std::make_unique<OpenWave::PermissionClient>()) {}

Contacts::~Contacts()
{
    if (m_link) m_link->stop();
    if (m_engine && !m_photos.isEmpty()) m_engine->removeImageProvider(m_photos);
}

Contacts::Done Contacts::called(const QJSValue &done)
{
    if (!done.isCallable()) return {};
    return [this, done](const QVariant &answer, const QString &error) {
        QJSEngine *engine = qjsEngine(this);
        if (!engine) return;
        const QJSValue result = done.call({engine->toScriptValue(answer), error});
        if (result.isError()) qWarning("%s:%d: %s", qUtf8Printable(result.property(QStringLiteral("fileName")).toString()),
            result.property(QStringLiteral("lineNumber")).toInt(), qUtf8Printable(result.toString()));
    };
}

void Contacts::setStatus(Status status, const QString &error)
{
    if (m_status == status && m_error == error) return;
    m_status = status;
    m_error = error;
    emit statusChanged();
}

// Nothing stays in an application that may not see the contacts any more.
void Contacts::refuse(const QString &error)
{
    if (!m_entries.isEmpty()) { m_entries.clear(); emit entriesChanged(); }
    setStatus(NoAccess, error);
}

void Contacts::setActive(bool active)
{
    if (m_active == active) return;
    m_active = active;
    emit activeChanged();
    if (active) start();
    else {
        ++m_turn;
        m_loading = m_again = false;
        // What has been loaded stays, so that a list doesn't disappear while the application is in the background.
        setStatus(Off);
    }
}

void Contacts::setEditing(bool editing)
{
    if (m_editing == editing) return;
    m_editing = editing;
    emit editingChanged();
    if (m_active && editing && !m_mayWrite) start();
}

void Contacts::setMayAsk(bool mayAsk)
{
    if (m_mayAsk == mayAsk) return;
    m_mayAsk = mayAsk;
    emit mayAskChanged();
    if (m_active && mayAsk && (m_status == NoAccess || (m_status == Ready && m_editing && !m_mayWrite))) start();
}

void Contacts::wantEntries()
{
    if (m_wanted) return;
    m_wanted = true;
    if (m_status == Ready) { setStatus(Loading); load(); }
}

// What may this application do? The Contacts application never has to ask the user.
void Contacts::start()
{
    setStatus(Loading);
    if (m_asking) return;
    if (!m_link) m_link = std::make_shared<Link>(this);
    m_link->post([link = m_link.get(), turn = ++m_turn] {
        const Answer answer = link->ask("GetAccess");
        const char *access = "";
        if (answer) g_variant_get(answer.value, "(&s)", &access);
        const bool okay = bool(answer), write = !qstrcmp(access, "write"), read = write || !qstrcmp(access, "read");
        link->back([turn, okay, read, write, message = answer.message](Contacts *contacts) {
            if (contacts->m_turn != turn) return;
            contacts->m_mayRead = read;
            contacts->m_mayWrite = write;
            if (!okay) contacts->setStatus(Unavailable, message);
            else if (write || (read && !contacts->m_editing)) contacts->load();
            else contacts->askUser();
        });
    });
}

void Contacts::askUser()
{
    const QString permission = m_editing ? QStringLiteral("contacts.write") : QStringLiteral("contacts.read");
    if (!m_mayAsk) {
        if (m_mayRead) load();
        else refuse();
        return;
    }
#ifdef OPENWAVE_CONTACTS_TESTING
    setProperty("questions", property("questions").toInt() + 1);
    if (m_mayRead) load();
    else refuse();
#else
    m_asking = true;
    const auto decided = [self = QPointer<Contacts>(this), permission, editing = m_editing](OpenWave::PermissionClient::Status answer, const QString &) {
        if (!self) return;
        self->m_asking = false;
        if (!self->m_active) return;
        if (self->m_editing != editing) { self->start(); return; }
        if (answer == OpenWave::PermissionClient::Granted) {
            self->m_refused.remove(permission);
            self->m_mayRead = true;
            self->m_mayWrite = editing;
            self->load();
            return;
        }
        self->m_refused.insert(permission);
        if (self->m_mayRead) self->load();
        else self->refuse();
    };
    // Somebody who has just said no isn't asked again by coming back. Settings can change it in the meantime.
    if (m_refused.contains(permission)) m_permissions->checkPermissionAsync(permission, decided);
    else m_permissions->requestPermissionAsync(permission, decided);
#endif
}

void Contacts::load()
{
    if (!m_wanted) { setStatus(Ready); return; }
    if (m_loading) { m_again = true; return; }
    m_loading = true;
    m_link->post([link = m_link.get(), turn = m_turn, language = QLocale().language()] {
        const Answer list = link->ask("List", nullptr, nullptr, 30000), names = link->ask("ListBooks");
        QList<ContactEntry> entries;
        QVariantList books;
        GVariantIter *iterator;
        if (list) {
            const ContactsOrder order(language);
            GVariant *fields;
            g_variant_get(list.value, "(aa{sv})", &iterator);
            while (g_variant_iter_next(iterator, "@a{sv}", &fields)) {
                entries.append(entryOf(mapOf(fields), order));
                g_variant_unref(fields);
            }
            g_variant_iter_free(iterator);
            std::sort(entries.begin(), entries.end(), [](const ContactEntry &one, const ContactEntry &other) {
                return one.order == other.order ? one.id < other.id : one.order < other.order;
            });
        }
        if (names) {
            const char *id, *name;
            g_variant_get(names.value, "(a(ss))", &iterator);
            while (g_variant_iter_next(iterator, "(&s&s)", &id, &name))
                books.append(QVariantMap{{QStringLiteral("id"), QString::fromUtf8(id)}, {QStringLiteral("name"), QString::fromUtf8(name)}});
            g_variant_iter_free(iterator);
        }
        link->back([turn, okay = bool(list), refused = list.refused(), message = list.message, entries, books](Contacts *contacts) {
            if (contacts->m_turn != turn) return;
            contacts->m_loading = false;
            if (!okay) {
                contacts->m_again = false;
                if (refused) contacts->refuse(message);
                else contacts->setStatus(Unavailable, message);
                return;
            }
            if (contacts->m_books != books) { contacts->m_books = books; emit contacts->booksChanged(); }
            if (contacts->m_entries != entries) { contacts->m_entries = entries; emit contacts->entriesChanged(); }
            contacts->setStatus(Ready);
            if (std::exchange(contacts->m_again, false)) contacts->load();
        });
    });
}

// The service says that something is different, or has just been started.
void Contacts::noticed(bool started)
{
    if (!m_active || m_asking) return;
    if (started && m_status != Ready) { start(); return; }
    if (m_status != Ready) { m_again = m_loading; return; }
    if (m_wanted) load();
    emit changed();
}

QVariant Contacts::readable(QVariantMap contact) const
{
    const QString photo = contact.value(QStringLiteral("photo")).toString(), id = contact.value(QStringLiteral("id")).toString();
    contact.insert(QStringLiteral("photo"), photoUrl(id, photo));
    return contact;
}

void Contacts::get(const QString &id, Done done)
{
    if (!m_link) m_link = std::make_shared<Link>(this);
    m_link->question("Get", g_variant_new("(s)", id.toUtf8().constData()), [this, done](const QVariant &contact, const QString &error) {
        if (done) done(error.isEmpty() ? readable(contact.toMap()) : QVariant(), error);
    }, [](Answer &answer) {
        GVariant *fields = g_variant_get_child_value(answer.value, 0);
        const QVariantMap contact = wholeOf(fields);
        g_variant_unref(fields);
        return QVariant(contact);
    });
}

void Contacts::save(const QVariantMap &contact, Done done)
{
    if (!m_link) m_link = std::make_shared<Link>(this);
    m_link->question("Save", g_variant_new("(@a{sv})", fieldsOf(contact)), done, [](Answer &answer) {
        const char *id;
        g_variant_get(answer.value, "(&s)", &id);
        return QVariant(QString::fromUtf8(id));
    });
}

void Contacts::remove(const QStringList &ids, Done done)
{
    if (!m_link) m_link = std::make_shared<Link>(this);
    m_link->question("Remove", g_variant_new("(@as)", listOf(ids)), done, {}, LongWait);
}

void Contacts::setPhoto(const QString &id, const QVariant &picture, Done done)
{
    if (!m_link) m_link = std::make_shared<Link>(this);
    m_link->post([link = m_link.get(), id, picture = plainValue(picture), done] {
        Answer answer;
        const QByteArray photo = photoOf(picture);
        GUnixFDList *files = photo.isEmpty() ? nullptr : filesWith(photo);
        if (files) answer = link->ask("SetPhoto", g_variant_new("(sh)", id.toUtf8().constData(), 0), files);
        else answer.message = QStringLiteral("This picture can't be opened");
        link->finish(answer, done, {});
    });
}

void Contacts::removePhoto(const QString &id, Done done)
{
    if (!m_link) m_link = std::make_shared<Link>(this);
    m_link->question("RemovePhoto", g_variant_new("(s)", id.toUtf8().constData()), done);
}

void Contacts::match(const QStringList &numbers, Done done)
{
    if (!m_link) m_link = std::make_shared<Link>(this);
    m_link->question("Match", g_variant_new("(@as)", listOf(numbers)), [this, done](const QVariant &found, const QString &error) {
        QVariantList people;
        for (const QVariant &one : found.toList()) people.append(one.toMap().isEmpty() ? QVariantMap() : readable(one.toMap()));
        if (done) done(people, error);
    }, [](Answer &answer) {
        QVariantList found;
        GVariantIter *iterator;
        const char *id, *name, *photo;
        g_variant_get(answer.value, "(a(sss))", &iterator);
        while (g_variant_iter_next(iterator, "(&s&s&s)", &id, &name, &photo))
            found.append(!*id ? QVariantMap() : QVariantMap{{QStringLiteral("id"), QString::fromUtf8(id)},
                {QStringLiteral("name"), QString::fromUtf8(name)}, {QStringLiteral("photo"), QString::fromUtf8(photo)}});
        g_variant_iter_free(iterator);
        return QVariant(found);
    });
}

void Contacts::importCards(const QByteArray &cards, Done done)
{
    if (!m_link) m_link = std::make_shared<Link>(this);
    m_link->post([link = m_link.get(), cards, done] {
        Answer answer;
        if (GUnixFDList *files = filesWith(cards)) answer = link->ask("Import", g_variant_new("(h)", 0), files, LongWait);
        else answer.message = QStringLiteral("There isn't enough memory");
        link->finish(answer, done, [](Answer &answer) {
            guint added, known;
            g_variant_get(answer.value, "(uu)", &added, &known);
            return QVariant(QVariantMap{{QStringLiteral("added"), added}, {QStringLiteral("known"), known}});
        });
    });
}

void Contacts::exportCards(const QStringList &ids, Done done)
{
    if (!m_link) m_link = std::make_shared<Link>(this);
    m_link->question("Export", g_variant_new("(@as)", listOf(ids)), done,
        [](Answer &answer) { return QVariant(contentOf(std::exchange(answer.file, -1))); }, LongWait);
}

void Contacts::photo(const QString &id, const QSize &size, std::function<void(const QImage &)> done)
{
    if (!m_link) m_link = std::make_shared<Link>(this);
    fetchPhoto(m_link.get(), id, size, [self = QPointer<Contacts>(this), link = m_link.get(), done = std::move(done)](const QImage &image) {
        QMetaObject::invokeMethod(QCoreApplication::instance(), [self, done, image] { if (self) done(image); }, Qt::QueuedConnection);
    });
}

QString Contacts::bookName(const QString &id) const
{
    for (const QVariant &book : m_books)
        if (book.toMap().value(QStringLiteral("id")).toString() == id) return book.toMap().value(QStringLiteral("name")).toString();
    return {};
}

QUrl Contacts::photoUrl(const QString &id, const QString &photo) const
{
    static int number = 0;
    if (id.isEmpty() || photo.isEmpty() || !m_link) return {};
    if (!m_engine) {
        m_engine = qmlEngine(this) ? qmlEngine(this) : qobject_cast<QQmlEngine *>(qjsEngine(this));
        if (!m_engine) return {};
        m_photos = QStringLiteral("openwave-contacts-%1").arg(++number);
        m_engine->addImageProvider(m_photos, new Photos(m_link));
    }
    // Every new photo has another name, so that the engine doesn't show the old one.
    return QUrl(QStringLiteral("image://%1/%2/%3").arg(m_photos, QString::fromLatin1(QUrl::toPercentEncoding(id)), photo));
}
