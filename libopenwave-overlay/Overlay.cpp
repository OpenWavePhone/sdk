#include "Overlay.h"
#include "OverlaySurface.h"
#include "PermissionClient.h"

#include <QQuickItem>
#include <algorithm>

namespace {

constexpr uint32_t AnchorTop = 1;
constexpr uint32_t AnchorBottom = 2;
constexpr uint32_t AnchorLeft = 4;
constexpr uint32_t AnchorRight = 8;

uint32_t anchorFor(Overlay::Edge edge)
{
    switch (edge) {
    case Overlay::Top: return AnchorTop;
    case Overlay::TopLeft: return AnchorTop | AnchorLeft;
    case Overlay::TopRight: return AnchorTop | AnchorRight;
    case Overlay::Left: return AnchorLeft;
    case Overlay::Center: return 0;
    case Overlay::Right: return AnchorRight;
    case Overlay::Bottom: return AnchorBottom;
    case Overlay::BottomLeft: return AnchorBottom | AnchorLeft;
    case Overlay::BottomRight: return AnchorBottom | AnchorRight;
    }
    return 0;
}

QSizeF sizeOf(const QQuickItem *item)
{
    if (!item)
        return QSizeF(1, 1);
    const qreal width = item->width() > 0 ? item->width() : item->implicitWidth();
    const qreal height = item->height() > 0 ? item->height() : item->implicitHeight();
    return QSizeF(std::max<qreal>(1, width), std::max<qreal>(1, height));
}

}

Overlay::Overlay(QObject *parent)
    : QObject(parent)
{
}

Overlay::~Overlay()
{
    closeWindow();
}

QQuickItem *Overlay::content() const
{
    return m_content;
}

void Overlay::setContent(QQuickItem *content)
{
    if (content == m_content)
        return;
    if (m_content) {
        m_content->disconnect(this);
        m_content->setParentItem(nullptr);
    }
    m_content = content;
    if (content) {
        connect(content, &QQuickItem::widthChanged, this, &Overlay::place);
        connect(content, &QQuickItem::heightChanged, this, &Overlay::place);
        connect(content, &QQuickItem::implicitWidthChanged, this, &Overlay::place);
        connect(content, &QQuickItem::implicitHeightChanged, this, &Overlay::place);
        if (m_window) {
            content->setParentItem(m_window->contentItem());
            place();
        }
    }
    emit contentChanged();
}

void Overlay::setShown(bool shown)
{
    if (shown == m_shown)
        return;
    m_shown = shown;
    emit shownChanged();
    if (m_complete)
        apply();
}

void Overlay::setEdge(Edge edge)
{
    if (edge == m_edge)
        return;
    m_edge = edge;
    emit edgeChanged();
    place();
}

void Overlay::setMargin(int margin)
{
    margin = std::max(0, margin);
    if (margin == m_margin)
        return;
    m_margin = margin;
    emit marginChanged();
    place();
}

void Overlay::classBegin()
{
    m_complete = false;
}

void Overlay::componentComplete()
{
    m_complete = true;
    apply();
}

void Overlay::apply()
{
    if (!m_shown) {
        closeWindow();
        setState(Hidden);
        return;
    }
    if (m_state == Requesting || m_state == Shown)
        return;
    if (!m_permissions)
        m_permissions = std::make_unique<OpenWave::PermissionClient>();
    setState(Requesting);
    m_permissions->requestPermissionAsync(QStringLiteral("overlay.display"),
        [guard = QPointer<Overlay>(this)](OpenWave::PermissionClient::Status status, const QString &error) {
            if (!guard || !guard->m_shown || guard->m_state != Requesting || guard->m_window)
                return;
            if (!error.isEmpty())
                qWarning().noquote() << "Overlay permission request failed:" << error;
            if (status == OpenWave::PermissionClient::Granted)
                guard->openWindow();
            else
                guard->finish(Denied);
        });
}

void Overlay::openWindow()
{
    auto *window = new OverlayWindow;
    m_window = window;
    connect(window, &OverlayWindow::placed, this, [this, window] {
        if (window != m_window)
            return;
        fit();
        setState(Shown);
    });
    connect(window, &OverlayWindow::closedByShell, this, [this, window] {
        if (window != m_window)
            return;
        const bool visible = m_state == Shown;
        finish(visible ? Hidden : Denied);
        if (visible)
            emit dismissed();
    });
    connect(window, &QWindow::widthChanged, this, &Overlay::fit);
    connect(window, &QWindow::heightChanged, this, &Overlay::fit);
    if (!window->attach()) {
        finish(Unavailable);
        return;
    }
    if (m_content)
        m_content->setParentItem(window->contentItem());
    place();
    window->setVisible(true);
}

void Overlay::closeWindow()
{
    if (!m_window)
        return;
    OverlayWindow *window = m_window;
    m_window = nullptr;
    if (m_content)
        m_content->setParentItem(nullptr);
    window->disconnect(this);
    window->setVisible(false);
    window->deleteLater();
}

void Overlay::place()
{
    if (!m_window)
        return;
    const QSize size = sizeOf(m_content).toSize();
    if (!m_window->isVisible())
        m_window->resize(size);
    m_window->request(size, anchorFor(m_edge), m_margin);
    fit();
}

void Overlay::fit()
{
    if (!m_window || !m_content)
        return;
    const QSizeF size = sizeOf(m_content);
    const qreal scale = std::min({ qreal(1), m_window->width() / size.width(), m_window->height() / size.height() });
    m_content->setTransformOrigin(QQuickItem::TopLeft);
    m_content->setScale(scale);
    m_content->setPosition(QPointF((m_window->width() - size.width() * scale) / 2,
                                   (m_window->height() - size.height() * scale) / 2));
}

void Overlay::finish(State state)
{
    closeWindow();
    const bool wasShown = m_shown;
    m_shown = false;
    setState(state);
    if (wasShown)
        emit shownChanged();
    if (state == Denied)
        emit denied();
}

void Overlay::setState(State state)
{
    if (state == m_state)
        return;
    m_state = state;
    emit stateChanged();
}
