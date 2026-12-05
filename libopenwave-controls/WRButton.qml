import QtQuick
import QtQuick.Controls
import OpenWave.Theme 1.0
import OpenWave.Fonts 1.0

Button {
    id: control

    property color textColor: WaterRouge.textColor
    property color surfaceColor: WaterRouge.surfaceColor
    property color pressedSurfaceColor: WaterRouge.neutralColor
    property bool reduceMotion: WaterRouge.reducedMotion
    property int fontPixelSize: 17
    property int fontWeight: Font.Normal

    implicitWidth: Math.max(112, label.implicitWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(WaterRouge.controlHeight, label.implicitHeight + topPadding + bottomPadding)
    leftPadding: 20
    rightPadding: 20
    topPadding: 12
    bottomPadding: 12
    focusPolicy: Qt.StrongFocus
    Accessible.name: text
    Accessible.role: Accessible.Button

    background: Rectangle {
        id: buttonSurface
        radius: WaterRouge.cornerRadiusMedium
        color: !control.enabled ? WaterRouge.surfaceColor
             : control.down ? control.pressedSurfaceColor
             : control.hovered ? WaterRouge.raisedSurfaceColor
             : control.surfaceColor
        border.width: control.visualFocus ? 2 : 1
        border.color: control.visualFocus ? WaterRouge.focusColor : "#24000000"
        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            height: 2
            radius: 1
            color: "#18000000"
        }
        Behavior on color {
            ColorAnimation { duration: control.reduceMotion ? 0 : WaterRouge.motionDurationShort }
        }
    }
    contentItem: Text {
        id: label
        text: control.text
        textFormat: Text.PlainText
        color: control.enabled ? control.textColor : WaterRouge.disabledTextColor
        font: Fonts.font(Math.round(control.fontPixelSize * WaterRouge.textScale), control.fontWeight)
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }
}
