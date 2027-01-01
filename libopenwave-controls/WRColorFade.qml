import QtQuick
import OpenWave.Theme 1.0

// One colour turns into another.
ColorAnimation {
    property bool reduceMotion: WaterRouge.reducedMotion
    property bool quick: false
    property bool slow: false

    duration: reduceMotion ? 0 : quick ? WRMotion.fast : slow ? WRMotion.slow : WRMotion.base
    easing.type: Easing.InOutQuad
}
