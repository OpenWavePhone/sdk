#include "ThemeManager.h"

#include <algorithm>
#include <iterator>
#include <QFileSystemWatcher>
#include <QFileInfo>
#include <QSettings>
#include <QTimer>
#include "../libopenwave-application-data/preferences.h"

namespace {
struct Palette {
    const char *name;
    const char *accent;
    const char *secondary;
    const char *highlight;
    const char *pressed;
    const char *selection;
    const char *focus;
};

constexpr Palette palettes[] = {
    {"ocean", "#00b7f0", "#31a9c2", "#00b7f0", "#087da0", "#3b91a6", "#55c8e8"},
    {"ocean-cyan", "#00c6d7", "#48d5df", "#00c6d7", "#008d9a", "#267f88", "#62e7ed"},
    {"rouge", "#dc536a", "#f08a8d", "#dc536a", "#a9384a", "#9d4050", "#f59ca7"},
    {"violet", "#a783ed", "#c2a6ff", "#a783ed", "#7352b5", "#685394", "#c9b1ff"},
    {"amber", "#e2a83e", "#f0c56e", "#e2a83e", "#a87318", "#87652c", "#ffd47b"}
};

const Palette &selectedPalette(const QString &name)
{
    for (const auto &palette : palettes)
        if (name == QLatin1String(palette.name)) return palette;
    return palettes[0];
}
}

ThemeManager::ThemeManager(QObject *parent)
    : QObject(parent)
{
    reload();
    auto *watcher = new QFileSystemWatcher(this);
    const QString path = openwavePreferencesPath();
    if (QFileInfo::exists(path)) watcher->addPath(path);
    connect(watcher, &QFileSystemWatcher::fileChanged, this, [this, watcher, path] {
        reload();
        if (QFileInfo::exists(path) && !watcher->files().contains(path)) watcher->addPath(path);
    });
    auto *refresh = new QTimer(this);
    refresh->setInterval(2000);
    connect(refresh, &QTimer::timeout, this, &ThemeManager::reload);
    refresh->start();
}

QString ThemeManager::palette() const { return m_palette; }

void ThemeManager::setPalette(const QString &paletteName)
{
    selectPalette(paletteName);
}

QStringList ThemeManager::availablePalettes() const
{
    QStringList result;
    for (const auto &palette : palettes) result.append(QLatin1String(palette.name));
    return result;
}

QColor ThemeManager::accentColor() const { return QColor(selectedPalette(m_palette).accent); }
QColor ThemeManager::secondaryAccentColor() const { return QColor(selectedPalette(m_palette).secondary); }
QColor ThemeManager::highlightColor() const { return QColor(selectedPalette(m_palette).highlight); }
QColor ThemeManager::pressedColor() const { return QColor(selectedPalette(m_palette).pressed); }
QColor ThemeManager::selectionColor() const { return QColor(selectedPalette(m_palette).selection); }
QColor ThemeManager::focusColor() const { return QColor(selectedPalette(m_palette).focus); }
QColor ThemeManager::textColor() const { return QColor(QStringLiteral("#202124")); }
QColor ThemeManager::secondaryTextColor() const { return QColor(QStringLiteral("#666a70")); }
QColor ThemeManager::disabledTextColor() const { return QColor(QStringLiteral("#96999e")); }
QColor ThemeManager::surfaceColor() const { return QColor(QStringLiteral("#dedede")); }
QColor ThemeManager::raisedSurfaceColor() const { return QColor(QStringLiteral("#f4f4f4")); }
QColor ThemeManager::neutralColor() const { return QColor(QStringLiteral("#d1d1d1")); }
QColor ThemeManager::borderColor() const { return QColor(QStringLiteral("#b9bbc0")); }
QColor ThemeManager::switchOffTrackColor() const { return QColor(QStringLiteral("#c4c4c7")); }
QString ThemeManager::fontFamily() const { return QStringLiteral("Source Sans Pro"); }
qreal ThemeManager::cornerRadiusSmall() const { return 8.0; }
qreal ThemeManager::cornerRadiusMedium() const { return 14.0; }
qreal ThemeManager::cornerRadiusLarge() const { return 22.0; }
qreal ThemeManager::controlHeight() const { return 52.0; }
int ThemeManager::motionDurationShort() const { return 140; }
int ThemeManager::motionDurationMedium() const { return 200; }
bool ThemeManager::reducedMotion() const { return m_reducedMotion; }

bool ThemeManager::selectPalette(const QString &paletteName)
{
    const bool valid = std::any_of(std::begin(palettes), std::end(palettes),
        [&paletteName](const Palette &candidate) { return paletteName == QLatin1String(candidate.name); });
    if (!valid) return false;
    QSettings settings(openwavePreferencesPath(), QSettings::IniFormat);
    settings.setValue(QStringLiteral("appearance/palette"), paletteName);
    settings.sync();
    if (settings.status() != QSettings::NoError) return false;
    reload();
    return true;
}

void ThemeManager::reload()
{
    QSettings settings(openwavePreferencesPath(), QSettings::IniFormat);
    const QString stored = settings.value(QStringLiteral("appearance/palette"), QStringLiteral("ocean")).toString();
    const QString next = availablePalettes().contains(stored) ? stored : QStringLiteral("ocean");
    const bool nextReducedMotion = settings.value(QStringLiteral("accessibility/reduceMotion"), false).toBool();
    if (next != m_palette) {
        m_palette = next;
        emit paletteChanged();
    }
    if (nextReducedMotion != m_reducedMotion) {
        m_reducedMotion = nextReducedMotion;
        emit accessibilityChanged();
    }
}
