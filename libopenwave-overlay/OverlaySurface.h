#pragma once

#include <QMargins>
#include <QQuickWindow>
#include <QSize>
#include <QtWaylandClient/private/qwaylandshellintegration_p.h>
#include <QtWaylandClient/private/qwaylandshellsurface_p.h>

#include "qwayland-wlr-layer-shell-unstable-v1.h"

class OverlayWindow : public QQuickWindow
{
    Q_OBJECT

public:
    OverlayWindow();
    bool attach();
    void request(const QSize &size, uint32_t anchor, int margin);
    QSize requestedSize() const { return m_requested; }
    uint32_t requestedAnchor() const { return m_anchor; }
    int requestedMargin() const { return m_margin; }

signals:
    void requestChanged();
    void placed();
    void closedByShell();

private:
    QSize m_requested { 1, 1 };
    uint32_t m_anchor = 0;
    int m_margin = 0;
};

class OverlayShell : public QtWaylandClient::QWaylandShellIntegrationTemplate<OverlayShell>,
                     public QtWayland::zwlr_layer_shell_v1
{
public:
    OverlayShell();
    ~OverlayShell() override;
    QtWaylandClient::QWaylandShellSurface *createShellSurface(QtWaylandClient::QWaylandWindow *window) override;
};

class OverlaySurface : public QtWaylandClient::QWaylandShellSurface, public QtWayland::zwlr_layer_surface_v1
{
    Q_OBJECT

public:
    OverlaySurface(struct ::zwlr_layer_surface_v1 *object, QtWaylandClient::QWaylandWindow *window);
    ~OverlaySurface() override;

    void applyConfigure() override;
    bool isExposed() const override;

private Q_SLOTS:
    void sendRequest();

protected:
    void zwlr_layer_surface_v1_configure(uint32_t serial, uint32_t width, uint32_t height) override;
    void zwlr_layer_surface_v1_closed() override;

private:
    QSize m_pendingSize;
    uint32_t m_pendingSerial = 0;
    uint32_t m_appliedSerial = UINT32_MAX;
    bool m_configured = false;
};
