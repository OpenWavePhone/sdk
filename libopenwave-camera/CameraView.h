#pragma once

#include "Camera.h"
#include <QPointer>
#include <QQuickItem>

// Shows what the camera sees. The picture fills the item, and what doesn't fit is left out at the sides.
class CameraView : public QQuickItem
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(Camera *camera READ camera WRITE setCamera NOTIFY cameraChanged)
    Q_PROPERTY(qreal zoom READ zoom WRITE setZoom NOTIFY zoomChanged)
    // Front cameras usually show a mirror image.
    Q_PROPERTY(bool mirrored READ mirrored WRITE setMirrored NOTIFY mirroredChanged)

public:
    explicit CameraView(QQuickItem *parent = nullptr);

    Camera *camera() const { return m_camera; }
    void setCamera(Camera *camera);
    qreal zoom() const { return m_zoom; }
    void setZoom(qreal zoom);
    bool mirrored() const { return m_mirrored; }
    void setMirrored(bool mirrored);

    // Where a point of this item is in the camera's whole picture, from 0 to 1, for Camera.measure()
    Q_INVOKABLE QPointF inPicture(qreal x, qreal y) const;

signals:
    void cameraChanged();
    void zoomChanged();
    void mirroredChanged();

protected:
    QSGNode *updatePaintNode(QSGNode *node, UpdatePaintNodeData *) override;

private:
    QRectF part() const;
    QPointer<Camera> m_camera;
    qreal m_zoom = 1;
    bool m_mirrored = false;
};
