#include "Camera.h"
#include "PermissionClient.h"
#include <QPointer>
#include <QSocketNotifier>
#include <functional>
#include <thread>
#undef signals
#include "OpenWaveIdentity.h"
#include <gio/gio.h>
#include <gio/gunixfdlist.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <unistd.h>

namespace {
constexpr auto service = "org.openwave.Camera", path = "/org/openwave/Camera", interface = "org.openwave.Camera1";
struct Event { quint32 slot, sequence; qint64 time; };
}

// The camera's memory and the socket that says which picture is new. Both stay until nobody uses a picture any more.
struct Camera::Stream {
    void *memory = MAP_FAILED;
    size_t size = 0;
    int events = -1, places = 0, stride = 0;
    QSize picture;
    ~Stream()
    {
        if (memory != MAP_FAILED) munmap(memory, size);
        if (events >= 0) close(events);
    }
};

// One picture that is in use. Its end, in any thread, gives its place in the memory back to the service.
struct Camera::Lease {
    std::shared_ptr<Stream> stream;
    quint32 slot;
    static void end(void *data)
    {
        auto *lease = static_cast<Lease *>(data);
        send(lease->stream->events, &lease->slot, sizeof(lease->slot), MSG_DONTWAIT | MSG_NOSIGNAL);
        delete lease;
    }
};

// The connection to the service has a thread of its own, where every question waits for its answer.
struct Camera::Link {
    Camera *camera;
    GMainContext *context = g_main_context_new();
    GMainLoop *loop = g_main_loop_new(context, false);
    GDBusConnection *bus = nullptr;
    GCancellable *cancel = g_cancellable_new();
    std::thread thread;

    explicit Link(Camera *object) : camera(object), thread([this] { run(); }) {}
    ~Link()
    {
        g_cancellable_cancel(cancel);
        post([this] { g_main_loop_quit(loop); });
        thread.join();
        g_object_unref(cancel);
        g_main_loop_unref(loop);
        g_main_context_unref(context);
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
                Camera *camera = static_cast<Link *>(data)->camera;
                QMetaObject::invokeMethod(camera, [camera] { if (camera->m_active && !camera->m_asking) camera->look(); }, Qt::QueuedConnection);
            };
            g_dbus_connection_signal_subscribe(bus, service, interface, "CamerasChanged", path, nullptr, G_DBUS_SIGNAL_FLAGS_NONE, changed, this, nullptr);
        }
        g_main_loop_run(loop);
        if (bus) {
            g_dbus_connection_close_sync(bus, nullptr, nullptr);
            g_object_unref(bus);
        }
        g_main_context_pop_thread_default(context);
    }
    void post(std::function<void()> work)
    {
        GSource *source = g_idle_source_new();
        g_source_set_priority(source, G_PRIORITY_DEFAULT);
        g_source_set_callback(source, [](gpointer data) -> gboolean { (*static_cast<std::function<void()> *>(data))(); return G_SOURCE_REMOVE; },
            new std::function<void()>(std::move(work)), [](gpointer data) { delete static_cast<std::function<void()> *>(data); });
        g_source_attach(source, context);
        g_source_unref(source);
    }
    // Only in the link's thread. The files belong to the caller.
    GVariant *ask(const char *method, GVariant *arguments, GUnixFDList **files, QString *name, QString *message, int wait = 5000)
    {
        GError *error = nullptr;
        GVariant *reply = nullptr;
        if (arguments) g_variant_ref_sink(arguments);
#ifdef OPENWAVE_CAMERA_TESTING
        char *owner = bus ? g_strdup(service) : nullptr;
#else
        char *owner = bus ? openwave_session_service_owner(bus, service, "/run/openwave/camerad.pid", &error) : nullptr;
#endif
        if (owner) reply = g_dbus_connection_call_with_unix_fd_list_sync(bus, owner, path, interface, method, arguments, nullptr,
            G_DBUS_CALL_FLAGS_NONE, wait, nullptr, files, cancel, &error);
        if (arguments) g_variant_unref(arguments);
        g_free(owner);
        if (!reply) {
            char *remote = error ? g_dbus_error_get_remote_error(error) : nullptr;
            if (remote) g_dbus_error_strip_remote_error(error);
            *name = QString::fromUtf8(remote);
            *message = error ? QString::fromUtf8(error->message) : QStringLiteral("The camera service is unavailable");
            g_free(remote);
            g_clear_error(&error);
        }
        return reply;
    }
    // Also only in the link's thread
    QVariantList cameras(bool *okay, QString *message)
    {
        QString name;
        QVariantList found;
        GVariant *reply = ask("ListCameras", nullptr, nullptr, &name, message);
        *okay = reply;
        if (!reply) return found;
        GVariantIter *list, *fields;
        g_variant_get(reply, "(aa{sv})", &list);
        while (g_variant_iter_next(list, "a{sv}", &fields)) {
            QVariantMap one;
            const char *key;
            GVariant *value;
            while (g_variant_iter_next(fields, "{&sv}", &key, &value)) {
                if (g_variant_is_of_type(value, G_VARIANT_TYPE_BOOLEAN)) one.insert(QString::fromUtf8(key), bool(g_variant_get_boolean(value)));
                else if (g_variant_is_of_type(value, G_VARIANT_TYPE_STRING)) one.insert(QString::fromUtf8(key), QString::fromUtf8(g_variant_get_string(value, nullptr)));
                g_variant_unref(value);
            }
            found.append(one);
            g_variant_iter_free(fields);
        }
        g_variant_iter_free(list);
        g_variant_unref(reply);
        return found;
    }
    void tell(const char *method, GVariant *arguments)
    {
        if (arguments) g_variant_ref_sink(arguments);
        post([this, method, arguments] {
            QString name, message;
            if (GVariant *reply = ask(method, arguments, nullptr, &name, &message)) g_variant_unref(reply);
            if (arguments) g_variant_unref(arguments);
        });
    }
    // Runs in the thread of the camera object, unless there was another turn in the meantime.
    void answer(int turn, std::function<void(Camera *)> work)
    {
        QMetaObject::invokeMethod(camera, [camera = camera, turn, work = std::move(work)] { if (camera->m_turn == turn) work(camera); },
            Qt::QueuedConnection);
    }
};

Camera::Camera(QObject *parent) : QObject(parent), m_permissions(std::make_unique<OpenWave::PermissionClient>()) {}

Camera::~Camera()
{
    m_link.reset();
    m_frame = {};
}

void Camera::setStatus(Status status, const QString &error)
{
    if (m_status == status && m_error == error) return;
    m_status = status;
    m_error = error;
    emit statusChanged();
}

void Camera::setActive(bool active)
{
    if (m_active == active) return;
    m_active = active;
    emit activeChanged();
    if (active) start();
    else stop();
}

void Camera::start()
{
    if (m_asking) return;
    if (!m_link) m_link = std::make_unique<Link>(this);
    const auto decided = [self = QPointer<Camera>(this)](OpenWave::PermissionClient::Status answer, const QString &) {
        if (!self) return;
        self->m_asking = false;
        if (answer != OpenWave::PermissionClient::Granted) { self->stop(); self->setStatus(NoAccess); }
        else if (self->m_active) self->look();
        else self->setStatus(Off);
    };
#ifdef OPENWAVE_CAMERA_TESTING
    decided(OpenWave::PermissionClient::Granted, {});
#else
    m_asking = true;
    // Somebody who has just said no isn't asked again by coming back. Settings can change it in the meantime.
    if (m_status == NoAccess) m_permissions->checkPermissionAsync(QStringLiteral("camera"), decided);
    else {
        setStatus(Starting);
        m_permissions->requestPermissionAsync(QStringLiteral("camera"), decided);
    }
#endif
}

// Which cameras are there? Then it opens one, if none is open yet.
void Camera::look()
{
    if (m_status != Running && m_status != NoCamera) setStatus(Starting);
    m_link->post([link = m_link.get(), turn = ++m_turn] {
        QString message;
        bool okay;
        const QVariantList cameras = link->cameras(&okay, &message);
        link->answer(turn, [okay, cameras, message](Camera *camera) {
            if (!okay) { camera->stop(); camera->setStatus(Unavailable, message); return; }
            const QVariant before = camera->m_cameras.value(camera->m_index);
            if (camera->m_cameras != cameras) {
                camera->m_cameras = cameras;
                // The numbers may have moved.
                const int index = qMax(0, int(cameras.indexOf(before)));
                emit camera->camerasChanged();
                if (camera->m_index != index) { camera->m_index = index; emit camera->indexChanged(); }
            }
            if (cameras.isEmpty()) { camera->stop(); camera->setStatus(NoCamera); }
            else if (!camera->m_stream) camera->open();
        });
    });
}

void Camera::open()
{
    setStatus(Starting);
    const QByteArray id = m_cameras.value(m_index).toMap().value(QStringLiteral("id")).toString().toUtf8();
    m_link->post([link = m_link.get(), turn = ++m_turn, id] {
        QString name, message;
        GUnixFDList *files = nullptr;
        GVariant *reply = link->ask("Open", g_variant_new("(s)", id.constData()), &files, &name, &message, 9000);
        auto stream = std::make_shared<Stream>();
        if (reply && files) {
            GVariant *fields;
            gint32 memory, events;
            guint width = 0, height = 0, stride = 0, places = 0;
            g_variant_get(reply, "(@a{sv}hh)", &fields, &memory, &events);
            g_variant_lookup(fields, "width", "u", &width);
            g_variant_lookup(fields, "height", "u", &height);
            g_variant_lookup(fields, "stride", "u", &stride);
            g_variant_lookup(fields, "slots", "u", &places);
            g_variant_unref(fields);
            const int file = g_unix_fd_list_get(files, memory, nullptr);
            stream->events = g_unix_fd_list_get(files, events, nullptr);
            if (width && height && width <= 16384 && height <= 16384 && stride >= width * 4 && stride <= 65536 * 4 && places && places <= 16) {
                stream->picture = QSize(int(width), int(height));
                stream->stride = int(stride);
                stream->places = int(places);
                stream->size = size_t(stride) * height * places;
                // More than there is in the file would end the application as soon as it looks there.
                if (file >= 0 && lseek(file, 0, SEEK_END) >= off_t(stream->size)) stream->memory = mmap(nullptr, stream->size, PROT_READ, MAP_SHARED, file, 0);
            }
            if (file >= 0) close(file);
        }
        if (reply) g_variant_unref(reply);
        if (files) g_object_unref(files);
        const bool okay = stream->memory != MAP_FAILED && stream->events >= 0, refused = name.endsWith(QLatin1String(".NoAccess"));
        link->answer(turn, [okay, refused, stream, message](Camera *camera) {
            if (!okay) {
                camera->stop();
                camera->setStatus(refused ? NoAccess : Unavailable, message);
                return;
            }
            camera->m_stream = stream;
            camera->m_notifier = new QSocketNotifier(stream->events, QSocketNotifier::Read, camera);
            connect(camera->m_notifier, &QSocketNotifier::activated, camera, &Camera::receive);
            if (camera->m_frameSize != stream->picture) { camera->m_frameSize = stream->picture; emit camera->frameSizeChanged(); }
            if (camera->m_light != 0) camera->m_link->tell("SetLight", g_variant_new("(d)", camera->m_light));
        });
    });
}

void Camera::receive()
{
    // Only the newest picture counts. The others go back at once.
    Event event;
    ssize_t count;
    QImage newest;
    while ((count = recv(m_stream->events, &event, sizeof(event), MSG_DONTWAIT)) == ssize_t(sizeof(event))) {
        if (event.slot >= quint32(m_stream->places)) continue;
        const auto *pixels = static_cast<const uchar *>(m_stream->memory) + size_t(event.slot) * m_stream->stride * m_stream->picture.height();
        newest = QImage(pixels, m_stream->picture.width(), m_stream->picture.height(), m_stream->stride, QImage::Format_RGB32, Lease::end,
                        new Lease{m_stream, event.slot});
    }
    const bool over = !(count < 0 && (errno == EAGAIN || errno == EINTR));
    if (!newest.isNull() && !over) {
        m_frame = newest;
        setStatus(Running);
        emit frameChanged();
    }
    if (over) ended();
}

// Somebody has pulled the camera out, or another application has it now.
void Camera::ended()
{
    const QString id = m_cameras.value(m_index).toMap().value(QStringLiteral("id")).toString();
    stop();
    if (!m_active) return;
    setStatus(Starting);
    m_link->post([link = m_link.get(), turn = ++m_turn, id] {
        QString message;
        bool okay, there = false;
        const QVariantList cameras = link->cameras(&okay, &message);
        for (const QVariant &camera : cameras) there |= camera.toMap().value(QStringLiteral("id")).toString() == id;
        link->answer(turn, [there](Camera *camera) {
            if (there) camera->setStatus(Unavailable, QStringLiteral("Another application is using the camera"));
            else camera->look();
        });
    });
}

void Camera::stop()
{
    ++m_turn;
    if (m_notifier) {
        m_notifier->setEnabled(false);
        m_notifier->deleteLater();
        m_notifier = nullptr;
    }
    // The service sees that the socket is closed. Close is for the case that a picture still holds it.
    if (m_stream) m_link->tell("Close", nullptr);
    m_stream.reset();
    if (!m_active) {
        m_frame = {};
        emit frameChanged();
        if (m_status != NoAccess) setStatus(Off);
    }
}

void Camera::setIndex(int index)
{
    if (index < 0 || index >= m_cameras.size() || index == m_index) return;
    m_index = index;
    emit indexChanged();
    if (!m_active || m_asking) return;
    stop();
    open();
}

void Camera::setLight(qreal light)
{
    light = qBound(-1.0, light, 1.0);
    if (m_light == light) return;
    m_light = light;
    emit lightChanged();
    if (m_stream) m_link->tell("SetLight", g_variant_new("(d)", light));
}

void Camera::measure(qreal x, qreal y)
{
    if (!m_stream) return;
    m_link->post([link = m_link.get(), turn = m_turn, x, y] {
        QString name, message;
        GVariant *reply = link->ask("Measure", g_variant_new("(dd)", x, y), nullptr, &name, &message);
        if (!reply) return;
        double light;
        g_variant_get(reply, "(d)", &light);
        g_variant_unref(reply);
        link->answer(turn, [light](Camera *camera) {
            if (camera->m_light == light) return;
            camera->m_light = light;
            emit camera->lightChanged();
        });
    });
}

void Camera::takePicture(qreal aspect, qreal zoom)
{
    if (!m_stream) { emit pictureFailed(QStringLiteral("The camera is off")); return; }
    m_link->post([link = m_link.get(), aspect, zoom] {
        GVariantBuilder options;
        g_variant_builder_init(&options, G_VARIANT_TYPE("a{sv}"));
        g_variant_builder_add(&options, "{sv}", "aspect", g_variant_new_double(aspect));
        g_variant_builder_add(&options, "{sv}", "zoom", g_variant_new_double(zoom));
        QString name, message;
        QByteArray jpeg;
        GUnixFDList *files = nullptr;
        GVariant *reply = link->ask("TakePicture", g_variant_new("(a{sv})", &options), &files, &name, &message, 15000);
        QString picture;
        if (reply) {
            const char *text;
            gint32 index;
            g_variant_get(reply, "(&sh)", &text, &index);
            picture = QString::fromUtf8(text);
            const int file = files ? g_unix_fd_list_get(files, index, nullptr) : -1;
            const off_t length = file >= 0 ? lseek(file, 0, SEEK_END) : 0;
            if (length > 0 && length < 256 * 1024 * 1024) {
                jpeg.resize(length);
                off_t done = 0;
                for (ssize_t count; done < length && (count = pread(file, jpeg.data() + done, size_t(length - done), done)) > 0;) done += count;
                jpeg.truncate(done);
            }
            if (file >= 0) close(file);
            g_variant_unref(reply);
        }
        if (files) g_object_unref(files);
        QMetaObject::invokeMethod(link->camera, [camera = link->camera, picture, jpeg, message] {
            if (picture.isEmpty()) emit camera->pictureFailed(message);
            else emit camera->pictureTaken(picture, jpeg);
        }, Qt::QueuedConnection);
    });
}
