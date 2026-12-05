#pragma once

class QQmlApplicationEngine;

namespace OpenWave {

class Application final
{
public:
    static bool initialize(QQmlApplicationEngine *engine = nullptr);
};

}
