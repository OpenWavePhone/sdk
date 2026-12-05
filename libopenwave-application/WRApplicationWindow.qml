import QtQuick
import QtQuick.Controls
import OpenWave.Application 1.0 as OpenWaveApplication
import OpenWave.Theme 1.0

ApplicationWindow {
    id: window

    property font applicationFont: OpenWaveApplication.Application.defaultFont
    readonly property real displayScale: OpenWaveApplication.Application.displayScale(window)
    readonly property real textScale: OpenWaveApplication.Application.textScale
    readonly property real uiScale: displayScale * textScale
    readonly property bool reduceMotion: OpenWaveApplication.Application.reducedMotion
    readonly property int applicationLayoutDirection: OpenWaveApplication.Application.layoutDirection

    color: OpenWaveApplication.Application.windowColor
}
