#include "CameraView.h"
#include <QQuickWindow>
#include <QSGImageNode>

CameraView::CameraView(QQuickItem *parent) : QQuickItem(parent)
{
    setFlag(ItemHasContents);
    setClip(true);
}

void CameraView::setCamera(Camera *camera)
{
    if (m_camera == camera) return;
    if (m_camera) disconnect(m_camera, nullptr, this, nullptr);
    m_camera = camera;
    if (camera) connect(camera, &Camera::frameChanged, this, &QQuickItem::update);
    emit cameraChanged();
    update();
}

void CameraView::setZoom(qreal zoom)
{
    zoom = qMax(zoom, 1.0);
    if (m_zoom == zoom) return;
    m_zoom = zoom;
    emit zoomChanged();
    update();
}

void CameraView::setMirrored(bool mirrored)
{
    if (m_mirrored == mirrored) return;
    m_mirrored = mirrored;
    emit mirroredChanged();
    update();
}

// The part of the camera's picture that is to be seen
QRectF CameraView::part() const
{
    const QSizeF whole = m_camera ? QSizeF(m_camera->frameSize()) : QSizeF();
    if (whole.isEmpty() || size().isEmpty()) return {};
    const QSizeF seen = size().scaled(whole, Qt::KeepAspectRatio) / m_zoom;
    return {QPointF(whole.width() - seen.width(), whole.height() - seen.height()) / 2, seen};
}

QPointF CameraView::inPicture(qreal x, qreal y) const
{
    const QRectF seen = part();
    if (seen.isEmpty()) return {0.5, 0.5};
    if (m_mirrored) x = width() - x;
    const QSizeF whole = m_camera->frameSize();
    return {qBound(0.0, (seen.x() + x / width() * seen.width()) / whole.width(), 1.0),
            qBound(0.0, (seen.y() + y / height() * seen.height()) / whole.height(), 1.0)};
}

QSGNode *CameraView::updatePaintNode(QSGNode *old, UpdatePaintNodeData *)
{
    auto *node = static_cast<QSGImageNode *>(old);
    const QImage frame = m_camera ? m_camera->frame() : QImage();
    if (frame.isNull() || size().isEmpty()) {
        delete node;
        return nullptr;
    }
    if (!node) {
        node = window()->createImageNode();
        node->setOwnsTexture(true);
        node->setFiltering(QSGTexture::Linear);
    }
    node->setTexture(window()->createTextureFromImage(frame, QQuickWindow::TextureIsOpaque));
    node->setRect(boundingRect());
    node->setSourceRect(part());
    node->setTextureCoordinatesTransform(m_mirrored ? QSGImageNode::MirrorHorizontally : QSGImageNode::NoTransform);
    return node;
}
