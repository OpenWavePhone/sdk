#pragma once

#include <QImage>
#include <QObject>
#include <QSize>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>
#include <memory>

class QSocketNotifier;
namespace OpenWave { class PermissionClient; }

// The camera of the phone, from OpenWave's camera service. It asks for the permission "camera" when it is turned on for the
// first time, which the application has to name in its Application.toml.
class Camera : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    // Whether the application wants the camera now. Turn it off when nobody sees the application.
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged)
    Q_PROPERTY(Status status READ status NOTIFY statusChanged)
    Q_PROPERTY(QString error READ error NOTIFY statusChanged)
    // Each has id, name, facing ("back", "front" or "external") and flash.
    Q_PROPERTY(QVariantList cameras READ cameras NOTIFY camerasChanged)
    Q_PROPERTY(int index READ index WRITE setIndex NOTIFY indexChanged)
    Q_PROPERTY(QSize frameSize READ frameSize NOTIFY frameSizeChanged)
    // From -1, dark, to 1, bright
    Q_PROPERTY(qreal light READ light WRITE setLight NOTIFY lightChanged)

public:
    enum Status { Off, Starting, Running, NoCamera, NoAccess, Unavailable };
    Q_ENUM(Status)

    explicit Camera(QObject *parent = nullptr);
    ~Camera() override;

    bool active() const { return m_active; }
    void setActive(bool active);
    Status status() const { return m_status; }
    QString error() const { return m_error; }
    QVariantList cameras() const { return m_cameras; }
    int index() const { return m_index; }
    void setIndex(int index);
    QSize frameSize() const { return m_frameSize; }
    qreal light() const { return m_light; }
    void setLight(qreal light);
    // The newest picture for the view. It uses the camera's memory, so keep a copy() if you need it for longer.
    QImage frame() const { return m_frame; }

    // Sets the light so that this place looks right. Both go from 0 to 1, inside the whole picture.
    Q_INVOKABLE void measure(qreal x, qreal y);
    // The middle of the picture with this width / height, enlarged by zoom. It is saved in Pictures/Camera.
    Q_INVOKABLE void takePicture(qreal aspect, qreal zoom = 1);

signals:
    void activeChanged();
    void statusChanged();
    void camerasChanged();
    void indexChanged();
    void frameSizeChanged();
    void lightChanged();
    void frameChanged();
    void pictureTaken(const QString &name, const QByteArray &jpeg);
    void pictureFailed(const QString &message);

private:
    struct Link;
    struct Stream;
    struct Lease;
    void start();
    void look();
    void open();
    void stop();
    void receive();
    void ended();
    void setStatus(Status status, const QString &error = {});

    std::unique_ptr<OpenWave::PermissionClient> m_permissions;
    std::unique_ptr<Link> m_link;
    std::shared_ptr<Stream> m_stream;
    QSocketNotifier *m_notifier = nullptr;
    QImage m_frame;
    QSize m_frameSize;
    QVariantList m_cameras;
    QString m_error;
    Status m_status = Off;
    qreal m_light = 0;
    int m_index = 0;
    // Answers to older questions don't count any more.
    int m_turn = 0;
    bool m_active = false, m_asking = false;
};
