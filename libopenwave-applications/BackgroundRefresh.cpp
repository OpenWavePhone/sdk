#include "BackgroundRefresh.h"

#include <QList>
#include <QPointer>
#include <algorithm>
#include <utility>

namespace {
struct Round {
    QList<BackgroundRefresh *> all;
    int busy = 0;
    std::function<void()> finished;
};

Round &current()
{
    static Round round;
    return round;
}

void oneLess()
{
    Round &round = current();
    if (--round.busy > 0)
        return;
    if (const auto finished = std::exchange(round.finished, nullptr))
        finished();
}
}

BackgroundRefresh::BackgroundRefresh(QObject *parent) : QObject(parent)
{
    current().all.append(this);
}

BackgroundRefresh::~BackgroundRefresh()
{
    current().all.removeOne(this);
    done();
}

void BackgroundRefresh::done()
{
    if (std::exchange(m_busy, false))
        oneLess();
}

void BackgroundRefresh::request(std::function<void()> finished)
{
    Round &round = current();
    // The previous round took too long. Whoever still works on it goes on with this one.
    if (const auto previous = std::exchange(round.finished, std::move(finished)))
        previous();
    // One more, so that nobody ends the round before everybody has been asked.
    ++round.busy;
    const QList<BackgroundRefresh *> all = round.all;
    const QList<QPointer<BackgroundRefresh>> objects(all.cbegin(), all.cend());
    for (const auto &object : objects) {
        if (!object)
            continue;
        if (!std::exchange(object->m_busy, true))
            ++round.busy;
        emit object->requested();
    }
    oneLess();
}
