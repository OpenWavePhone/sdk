pragma Singleton
import QtQuick

// How OpenWave moves: every duration and the arithmetic of letting go, once for the shell and all apps.
// WRMove, WRFade, WRColorFade and WRUnfold in OpenWave.Controls are made of it. Use those where you can.
QtObject {
    readonly property int fast: Theme.motionDurationShort
    readonly property int leave: 160
    readonly property int base: Theme.motionDurationMedium
    readonly property int slow: 360
    readonly property int reducedFade: 120

    readonly property real pressScale: 0.92
    readonly property int pressIn: 80
    readonly property int pressOut: 200
    readonly property int pulse: 420

    readonly property real rowLag: 0.07
    readonly property real projectionTime: 0.18
    readonly property int coverRadius: 8
    readonly property real coverPress: 0.97
    readonly property real depthScale: 0.07
    readonly property real depthDim: 0.6

    function duration(normal, reduced) {
        return reduced ? reducedFade : normal
    }
    function clamp(value, low, high) {
        return Math.max(low, Math.min(high, value))
    }
    // After the finger lets go: the rest of the way, at most as slowly as it was moving
    function settleDuration(remaining, velocity) {
        const distance = clamp(remaining, 0, 1)
        const speed = Math.abs(velocity || 0)
        const byDistance = 180 + 180 * distance
        const byVelocity = speed > 0.05 ? 1000 * distance / speed : byDistance
        return Math.round(clamp(Math.min(byDistance, byVelocity), 150, slow))
    }
    function projected(progress, velocity) {
        return progress + (velocity || 0) * projectionTime
    }
}
