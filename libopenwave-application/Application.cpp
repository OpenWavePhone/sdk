#include "Application.h"

#include <OpenWave/FontManager.h>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QThread>

bool OpenWave::Application::initialize(QQmlApplicationEngine *engine)
{
    auto *application = qobject_cast<QGuiApplication *>(QCoreApplication::instance());
    if (!application || QThread::currentThread() != application->thread())
        return false;

    OpenWave::FontManager::initialize();
    if (engine) {
        const QStringList paths{QStringLiteral("/usr/qml"), QStringLiteral("/usr/lib64/qt6/qml")};
        for (const QString &path : paths)
            if (!engine->importPathList().contains(path)) engine->addImportPath(path);
    }
    return true;
}
