#pragma once

#include <QObject>
#include <functional>

// The moments in which an application may look for news while it isn't on the screen. In between it sleeps, and nothing of it
// runs. It needs background_refresh = true in the Application.toml. OpenWave decides how often it happens.
class BackgroundRefresh : public QObject
{
    Q_OBJECT

public:
    explicit BackgroundRefresh(QObject *parent = nullptr);
    ~BackgroundRefresh() override;

    // Lets the application sleep again. Without it, that happens after 20 seconds, whatever it is doing then.
    Q_INVOKABLE void done();

    // For ApplicationChannel. finished is called once, when all objects are done.
    static void request(std::function<void()> finished);

signals:
    void requested();

private:
    bool m_busy = false;
};
