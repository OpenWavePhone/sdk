pragma Singleton
import QtQuick

QtObject {
    readonly property color accentColor: Theme.accentColor
    readonly property color secondaryAccentColor: Theme.secondaryAccentColor
    readonly property color highlightColor: Theme.highlightColor
    readonly property color pressedColor: Theme.pressedColor
    readonly property color selectionColor: Theme.selectionColor
    readonly property color focusColor: Theme.focusColor
    readonly property color textColor: Theme.textColor
    readonly property color secondaryTextColor: Theme.secondaryTextColor
    readonly property color disabledTextColor: Theme.disabledTextColor
    readonly property color surfaceColor: Theme.surfaceColor
    readonly property color raisedSurfaceColor: Theme.raisedSurfaceColor
    readonly property color neutralColor: Theme.neutralColor
    readonly property color borderColor: Theme.borderColor
    readonly property color switchOffTrackColor: Theme.switchOffTrackColor
    readonly property string fontFamily: Theme.fontFamily
    readonly property string palette: Theme.palette
    readonly property var availablePalettes: Theme.availablePalettes
    readonly property real cornerRadiusSmall: Theme.cornerRadiusSmall
    readonly property real cornerRadiusMedium: Theme.cornerRadiusMedium
    readonly property real cornerRadiusLarge: Theme.cornerRadiusLarge
    readonly property real controlHeight: Theme.controlHeight
    readonly property int motionDurationShort: Theme.motionDurationShort
    readonly property int motionDurationMedium: Theme.motionDurationMedium
    readonly property bool reducedMotion: Theme.reducedMotion
    property real textScale: 1.0
    onTextScaleChanged: {
        const bounded = Math.max(0.8, Math.min(2.0, textScale))
        if (bounded !== textScale) textScale = bounded
    }

    function selectPalette(name) {
        return Theme.selectPalette(name)
    }
}
