#include "ApplicationCover.h"

#include "qwayland-openwave-cover-v1.h"

#include <QCoreApplication>
#include <QEvent>
#include <QGuiApplication>
#include <QImage>
#include <QImageReader>
#include <QJSValue>
#include <QPlatformSurfaceEvent>
#include <QtWaylandClient/QWaylandClientExtensionTemplate>
#include <qpa/qplatformnativeinterface.h>
#include <sys/mman.h>
#include <unistd.h>

namespace {
constexpr int pictureWidth = 530;
constexpr int pictureHeight = 890;
constexpr int headlineLength = 120;
constexpr int detailLength = 300;
constexpr int lineCount = 12;

class CoverManager : public QWaylandClientExtensionTemplate<CoverManager>,
                     public QtWayland::openwave_cover_manager_v1
{
public:
    CoverManager() : QWaylandClientExtensionTemplate<CoverManager>(1) {}
};

CoverManager *coverManager()
{
    static QPointer<CoverManager> manager;
    if (!manager && QGuiApplication::platformName().startsWith(QStringLiteral("wayland"))) {
        manager = new CoverManager;
        manager->setParent(QCoreApplication::instance());
    }
    return manager;
}

QImage readPicture(const QUrl &url)
{
    const QString path = url.isLocalFile() ? url.toLocalFile()
        : url.scheme() == QStringLiteral("qrc") ? QLatin1Char(':') + url.path() : url.toString();
    QImageReader reader(path);
    reader.setAutoTransform(true);
    const QSize source = reader.size();
    const QSize wanted(pictureHeight, pictureHeight);
    if (source.width() > wanted.width() && source.height() > wanted.height())
        reader.setScaledSize(source.scaled(wanted, Qt::KeepAspectRatioByExpanding));
    QImage image = reader.read();
    if (image.isNull())
        return image;
    image = image.scaled(pictureWidth, pictureHeight, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
    return image.copy((image.width() - pictureWidth) / 2, (image.height() - pictureHeight) / 2,
                      pictureWidth, pictureHeight).convertToFormat(QImage::Format_RGB32);
}

int pixelFile(const QImage &image)
{
    const int fd = memfd_create("openwave-cover", MFD_CLOEXEC);
    if (fd < 0)
        return -1;
    const qsizetype row = qsizetype(image.width()) * 4;
    for (int line = 0; line < image.height(); ++line) {
        if (write(fd, image.constScanLine(line), size_t(row)) != row) {
            close(fd);
            return -1;
        }
    }
    return fd;
}
}

struct ApplicationCover::Private {
    struct Cover : public QtWayland::openwave_cover_v1 {
        Cover(struct ::openwave_cover_v1 *object, ApplicationCover *owner)
            : QtWayland::openwave_cover_v1(object), owner(owner) {}
        ~Cover() override { destroy(); }
        void openwave_cover_v1_refresh() override { emit owner->refreshRequested(); }
        ApplicationCover *owner;
    };
    std::unique_ptr<Cover> cover;
    wl_surface *surface = nullptr;
};

ApplicationCover::ApplicationCover(QObject *parent)
    : QObject(parent), d(std::make_unique<Private>())
{
    m_timer.setSingleShot(true);
    m_timer.setInterval(100);
    connect(&m_timer, &QTimer::timeout, this, &ApplicationCover::publish);
    if (CoverManager *manager = coverManager())
        connect(manager, &CoverManager::activeChanged, this, &ApplicationCover::schedule);
}

ApplicationCover::~ApplicationCover()
{
    release();
}

QWindow *ApplicationCover::window() const { return m_window; }
ApplicationCover::Style ApplicationCover::style() const { return m_style; }
QString ApplicationCover::headline() const { return m_headline; }
QString ApplicationCover::detail() const { return m_detail; }
QColor ApplicationCover::accent() const { return m_accent; }
QUrl ApplicationCover::picture() const { return m_picture; }
QVariantList ApplicationCover::lines() const { return m_lines; }

QQmlListProperty<QObject> ApplicationCover::data()
{
    return QQmlListProperty<QObject>(this, &m_data);
}

void ApplicationCover::setLines(const QVariantList &lines)
{
    QVariantList rows;
    for (const QVariant &entry : lines.mid(0, lineCount)) {
        const QVariant value = entry.userType() == qMetaTypeId<QJSValue>()
            ? entry.value<QJSValue>().toVariant() : entry;
        const QVariantMap map = value.typeId() == QMetaType::QString
            ? QVariantMap{{QStringLiteral("text"), value}} : value.toMap();
        rows.append(QVariantMap{
            {QStringLiteral("text"), map.value(QStringLiteral("text")).toString().left(headlineLength)},
            {QStringLiteral("value"), map.value(QStringLiteral("value")).toString().left(headlineLength)},
            {QStringLiteral("marker"), map.value(QStringLiteral("marker")).toString()}});
    }
    if (m_lines == rows)
        return;
    m_lines = rows;
    emit linesChanged();
    schedule();
}

void ApplicationCover::setWindow(QWindow *window)
{
    if (m_window == window)
        return;
    release();
    if (m_window)
        m_window->removeEventFilter(this);
    m_window = window;
    if (m_window)
        m_window->installEventFilter(this);
    emit windowChanged();
    schedule();
}

void ApplicationCover::setStyle(Style style)
{
    if (m_style == style)
        return;
    m_style = style;
    emit styleChanged();
    schedule();
}

void ApplicationCover::setHeadline(const QString &headline)
{
    if (m_headline == headline)
        return;
    m_headline = headline;
    emit headlineChanged();
    schedule();
}

void ApplicationCover::setDetail(const QString &detail)
{
    if (m_detail == detail)
        return;
    m_detail = detail;
    emit detailChanged();
    schedule();
}

void ApplicationCover::setAccent(const QColor &accent)
{
    if (m_accent == accent)
        return;
    m_accent = accent;
    emit accentChanged();
    schedule();
}

void ApplicationCover::setPicture(const QUrl &picture)
{
    if (m_picture == picture)
        return;
    m_picture = picture;
    m_pictureChanged = true;
    emit pictureChanged();
    schedule();
}

bool ApplicationCover::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_window) {
        if (event->type() == QEvent::Hide
            || (event->type() == QEvent::PlatformSurface
                && static_cast<QPlatformSurfaceEvent *>(event)->surfaceEventType()
                    == QPlatformSurfaceEvent::SurfaceAboutToBeDestroyed))
            release();
        else if (event->type() == QEvent::Expose)
            schedule();
    }
    return QObject::eventFilter(watched, event);
}

void ApplicationCover::schedule()
{
    if (!m_timer.isActive())
        m_timer.start();
}

void ApplicationCover::release()
{
    d->cover.reset();
    d->surface = nullptr;
}

void ApplicationCover::publish()
{
    CoverManager *manager = coverManager();
    if (!manager || !manager->isActive() || !m_window || !m_window->handle())
        return;
    auto *surface = static_cast<wl_surface *>(
        QGuiApplication::platformNativeInterface()->nativeResourceForWindow("surface", m_window));
    if (!surface)
        return;
    if (surface != d->surface) {
        release();
        d->cover = std::make_unique<Private::Cover>(manager->get_cover(surface), this);
        d->surface = surface;
        m_pictureChanged = true;
    }
    d->cover->set_style(uint32_t(m_style));
    d->cover->set_text(m_headline.left(headlineLength), m_detail.left(detailLength));
    d->cover->set_accent(m_accent.isValid() ? (m_accent.rgb() | 0xff000000u) : 0u);
    if (m_pictureChanged) {
        m_pictureChanged = false;
        const QImage image = m_picture.isEmpty() ? QImage() : readPicture(m_picture);
        const int fd = image.isNull() ? -1 : pixelFile(image);
        if (fd >= 0) {
            d->cover->set_picture(fd, image.width(), image.height());
            close(fd);
        } else {
            d->cover->unset_picture();
        }
    }
    d->cover->clear_lines();
    for (const QVariant &entry : std::as_const(m_lines)) {
        const QVariantMap row = entry.toMap();
        const QString marker = row.value(QStringLiteral("marker")).toString();
        d->cover->add_line(row.value(QStringLiteral("text")).toString(), row.value(QStringLiteral("value")).toString(),
                           marker == QStringLiteral("folder") ? 1u : marker == QStringLiteral("file") ? 2u : 0u);
    }
    d->cover->commit();
}
