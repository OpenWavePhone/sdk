import QtQuick
import QtQuick.Controls
import OpenWave.Theme 1.0
import OpenWave.Fonts 1.0

RadioButton {
    id: control

    property color selectedColor: WaterRouge.accentColor
    property color textColor: WaterRouge.textColor
    property int fontPixelSize: 17
    property int indicatorSize: 24

    implicitWidth: Math.max(112, label.implicitWidth + indicator.width + 16)
    implicitHeight: Math.max(52, label.implicitHeight + 12)
    spacing: 12
    focusPolicy: Qt.StrongFocus
    Accessible.name: text
    Accessible.role: Accessible.RadioButton
    Accessible.checkable: true
    Accessible.checked: checked

    indicator: Rectangle {
        id: indicator
        implicitWidth: control.indicatorSize
        implicitHeight: control.indicatorSize
        x: control.leftPadding
        y: control.topPadding + (control.availableHeight - height) / 2
        radius: width / 2
        color: WaterRouge.raisedSurfaceColor
        border.width: control.visualFocus ? 2 : 1
        border.color: control.visualFocus ? WaterRouge.focusColor : (control.checked ? control.selectedColor : WaterRouge.borderColor)
        Rectangle {
            anchors.centerIn: parent
            width: 12
            height: 12
            radius: 6
            color: control.selectedColor
            visible: control.checked
        }
    }
    contentItem: Text {
        id: label
        text: control.text
        textFormat: Text.PlainText
        color: control.enabled ? control.textColor : WaterRouge.disabledTextColor
        font: Fonts.font(Math.round(control.fontPixelSize * WaterRouge.textScale), Font.Normal)
        verticalAlignment: Text.AlignVCenter
        leftPadding: indicator.width + control.spacing
    }
    background: Rectangle {
        color: control.hovered ? "#0a000000" : "transparent"
        radius: WaterRouge.cornerRadiusSmall
        border.width: control.visualFocus ? 2 : 0
        border.color: WaterRouge.focusColor
    }
}
