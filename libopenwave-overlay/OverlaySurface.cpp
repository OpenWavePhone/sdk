#include "OverlaySurface.h"

#include <QSurfaceFormat>
#include <QtWaylandClient/private/qwaylandwindow_p.h>

OverlayWindow::OverlayWindow()
{
    QSurfaceFormat surface = format();
    surface.setAlphaBufferSize(8);
    setFormat(surface);
    setColor(Qt::transparent);
    setFlags(Qt::Window | Qt::FramelessWindowHint);
}

bool OverlayWindow::attach()
{
    create();
    auto *platform = dynamic_cast<QtWaylandClient::QWaylandWindow *>(handle());
    if (!platform)
        return false;
    static OverlayShell *shell = nullptr;
    if (!shell) {
        auto *created = new OverlayShell;
        if (!created->initialize(platform->display())) {
            delete created;
            return false;
        }
        shell = created;
    }
    platform->setShellIntegration(shell);
    return true;
}

void OverlayWindow::request(const QSize &size, uint32_t anchor, int margin)
{
    if (size == m_requested && anchor == m_anchor && margin == m_margin)
        return;
    m_requested = size;
    m_anchor = anchor;
    m_margin = margin;
    emit requestChanged();
}

OverlayShell::OverlayShell()
    : QtWaylandClient::QWaylandShellIntegrationTemplate<OverlayShell>(4)
{
}

OverlayShell::~OverlayShell() = default;

QtWaylandClient::QWaylandShellSurface *OverlayShell::createShellSurface(QtWaylandClient::QWaylandWindow *window)
{
    if (!isActive())
        return nullptr;
    struct ::zwlr_layer_surface_v1 *object = get_layer_surface(window->wlSurface(), nullptr, layer_top,
                                                               QStringLiteral("openwave-overlay"));
    return new OverlaySurface(object, window);
}

OverlaySurface::OverlaySurface(struct ::zwlr_layer_surface_v1 *object, QtWaylandClient::QWaylandWindow *window)
    : QtWaylandClient::QWaylandShellSurface(window)
    , QtWayland::zwlr_layer_surface_v1(object)
{
    set_keyboard_interactivity(keyboard_interactivity_none);
    if (auto *overlay = qobject_cast<OverlayWindow *>(window->window()))
        connect(overlay, &OverlayWindow::requestChanged, this, &OverlaySurface::sendRequest);
    sendRequest();
}

OverlaySurface::~OverlaySurface()
{
    destroy();
}

void OverlaySurface::sendRequest()
{
    auto *overlay = qobject_cast<OverlayWindow *>(window()->window());
    if (!overlay)
        return;
    const QSize size = overlay->requestedSize();
    const int margin = overlay->requestedMargin();
    set_size(uint32_t(size.width()), uint32_t(size.height()));
    set_anchor(overlay->requestedAnchor());
    set_margin(margin, margin, margin, margin);
    window()->commit();
}

void OverlaySurface::zwlr_layer_surface_v1_configure(uint32_t serial, uint32_t width, uint32_t height)
{
    m_pendingSerial = serial;
    m_pendingSize = QSize(int(width), int(height));
    if (!m_configured)
        applyConfigure();
    else
        window()->applyConfigureWhenPossible();
}

void OverlaySurface::applyConfigure()
{
    if (m_pendingSerial == m_appliedSerial)
        return;
    m_appliedSerial = m_pendingSerial;
    m_configured = true;
    ack_configure(m_appliedSerial);
    if (!m_pendingSize.isEmpty())
        resizeFromApplyConfigure(m_pendingSize);
    window()->updateExposure();
    if (auto *overlay = qobject_cast<OverlayWindow *>(window()->window()))
        QMetaObject::invokeMethod(overlay, &OverlayWindow::placed, Qt::QueuedConnection);
}

bool OverlaySurface::isExposed() const
{
    return m_configured;
}

void OverlaySurface::zwlr_layer_surface_v1_closed()
{
    if (auto *overlay = qobject_cast<OverlayWindow *>(window()->window()))
        QMetaObject::invokeMethod(overlay, &OverlayWindow::closedByShell, Qt::QueuedConnection);
}
