import QtQuick
import OpenWave.Theme 1.0

// Something appears, disappears or gives way to something else. As long as a WRMove beside it.
NumberAnimation {
    property bool reduceMotion: WaterRouge.reducedMotion
    property bool quick: false
    property bool slow: false
    property bool leaving: false

    duration: reduceMotion ? 0 : quick ? WRMotion.fast : slow ? WRMotion.slow : leaving ? WRMotion.leave : WRMotion.base
    easing.type: Easing.InOutQuad
}
