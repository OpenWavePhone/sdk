pragma Singleton
import QtQuick
import OpenWave.Fonts 1.0
import OpenWave.Theme 1.0

QtObject {
    readonly property font defaultFont: Fonts.defaultFont
    readonly property string fontFamily: Fonts.family
    readonly property real textScale: WaterRouge.textScale
    readonly property bool reducedMotion: WaterRouge.reducedMotion
    readonly property int layoutDirection: Qt.application.layoutDirection
    readonly property bool rightToLeft: layoutDirection === Qt.RightToLeft
    readonly property color windowColor: WaterRouge.surfaceColor

    function displayScale(window) {
        return window && window.screen ? window.screen.devicePixelRatio : 1.0
    }
}
