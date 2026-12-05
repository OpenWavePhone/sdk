import QtQuick
import QtQuick.Controls
import OpenWave.Theme 1.0
import OpenWave.Fonts 1.0

Switch {
    id: control

    property color onTrackColor: WaterRouge.accentColor
    property color offTrackColor: WaterRouge.switchOffTrackColor
    property color thumbColor: WaterRouge.raisedSurfaceColor
    property bool reduceMotion: WaterRouge.reducedMotion
    property int fontPixelSize: 17

    implicitWidth: Math.max(112, label.implicitWidth + indicator.width + 18)
    implicitHeight: Math.max(52, label.implicitHeight + 14)
    spacing: 14
    focusPolicy: Qt.StrongFocus
    Accessible.name: text
    Accessible.role: Accessible.CheckBox
    Accessible.checked: checked

    indicator: Item {
        id: indicator
        width: 56
        height: 32
        x: control.mirrored ? control.width - width - control.rightPadding : control.leftPadding
        y: control.topPadding + (control.availableHeight - height) / 2

        Rectangle {
            anchors.fill: parent
            radius: height / 2
            color: control.checked ? control.onTrackColor : control.offTrackColor
            opacity: control.enabled ? 1 : 0.55
            border.width: control.visualFocus ? 2 : 0
            border.color: WaterRouge.focusColor
            Behavior on color {
                ColorAnimation { duration: control.reduceMotion ? 0 : WaterRouge.motionDurationShort }
            }
        }
        Rectangle {
            width: 26
            height: 26
            radius: 13
            y: 3
            x: control.checked ? parent.width - width - 3 : 3
            color: control.thumbColor
            border.color: "#1f000000"
            border.width: 1
            Behavior on x {
                NumberAnimation { duration: control.reduceMotion ? 0 : WaterRouge.motionDurationMedium; easing.type: Easing.OutCubic }
            }
        }
    }
    contentItem: Text {
        id: label
        text: control.text
        textFormat: Text.PlainText
        color: control.enabled ? WaterRouge.textColor : WaterRouge.disabledTextColor
        font: Fonts.font(Math.round(control.fontPixelSize * WaterRouge.textScale), Font.Normal)
        verticalAlignment: Text.AlignVCenter
        leftPadding: control.mirrored ? 0 : indicator.width + control.spacing
        rightPadding: control.mirrored ? indicator.width + control.spacing : 0
    }
    background: Rectangle {
        color: control.hovered ? "#0a000000" : "transparent"
        border.width: control.visualFocus ? 2 : 0
        border.color: WaterRouge.focusColor
        radius: WaterRouge.cornerRadiusSmall
    }
}
