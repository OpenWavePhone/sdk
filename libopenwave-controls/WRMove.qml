import QtQuick
import OpenWave.Theme 1.0

// Something moves, turns or grows. It slows down into its new place.
NumberAnimation {
    property bool reduceMotion: WaterRouge.reducedMotion
    property bool quick: false   // small things: marks, handles, a card under the finger
    property bool slow: false    // across the whole screen
    property bool leaving: false // going away: shorter, and faster towards the end
    property bool popping: false // a little too far, and back

    duration: reduceMotion ? 0 : quick ? WRMotion.fast : slow ? WRMotion.slow : leaving ? WRMotion.leave : WRMotion.base
    easing.type: leaving ? Easing.InCubic : popping ? Easing.OutBack : slow ? Easing.InOutCubic : Easing.OutCubic
}
