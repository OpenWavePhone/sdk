#pragma once

#include <QObject>
#include <QPointer>
#include <QQmlParserStatus>
#include <QQuickItem>
#include <QtQml/qqmlregistration.h>
#include <memory>

class OverlayWindow;
namespace OpenWave { class PermissionClient; }

class Overlay : public QObject, public QQmlParserStatus
{
    Q_OBJECT
    Q_INTERFACES(QQmlParserStatus)
    QML_ELEMENT
    Q_PROPERTY(QQuickItem *content READ content WRITE setContent NOTIFY contentChanged)
    Q_PROPERTY(bool shown READ shown WRITE setShown NOTIFY shownChanged)
    Q_PROPERTY(Edge edge READ edge WRITE setEdge NOTIFY edgeChanged)
    Q_PROPERTY(int margin READ margin WRITE setMargin NOTIFY marginChanged)
    Q_PROPERTY(State state READ state NOTIFY stateChanged)
    Q_CLASSINFO("DefaultProperty", "content")

public:
    enum Edge { Top, TopLeft, TopRight, Left, Center, Right, Bottom, BottomLeft, BottomRight };
    Q_ENUM(Edge)
    enum State { Hidden, Requesting, Shown, Denied, Unavailable };
    Q_ENUM(State)

    explicit Overlay(QObject *parent = nullptr);
    ~Overlay() override;

    QQuickItem *content() const;
    void setContent(QQuickItem *content);
    bool shown() const { return m_shown; }
    void setShown(bool shown);
    Edge edge() const { return m_edge; }
    void setEdge(Edge edge);
    int margin() const { return m_margin; }
    void setMargin(int margin);
    State state() const { return m_state; }

    void classBegin() override;
    void componentComplete() override;

signals:
    void contentChanged();
    void shownChanged();
    void edgeChanged();
    void marginChanged();
    void stateChanged();
    void dismissed();
    void denied();

private:
    void apply();
    void openWindow();
    void closeWindow();
    void place();
    void fit();
    void finish(State state);
    void setState(State state);

    std::unique_ptr<OpenWave::PermissionClient> m_permissions;
    QPointer<QQuickItem> m_content;
    QPointer<OverlayWindow> m_window;
    Edge m_edge = TopRight;
    State m_state = Hidden;
    int m_margin = 16;
    bool m_shown = false;
    bool m_complete = true;
};
