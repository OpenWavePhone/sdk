import QtQuick
import QtQuick.Controls
import OpenWave.Theme 1.0
import OpenWave.Fonts 1.0

CheckBox {
    id: control

    property color selectedColor: WaterRouge.accentColor
    property color boxColor: WaterRouge.raisedSurfaceColor
    property color textColor: WaterRouge.textColor
    property int fontPixelSize: 17
    property int indicatorSize: 24

    implicitWidth: Math.max(112, label.implicitWidth + indicator.width + 16)
    implicitHeight: Math.max(52, label.implicitHeight + 12)
    spacing: 12
    focusPolicy: Qt.StrongFocus
    Accessible.name: text
    Accessible.role: Accessible.CheckBox
    Accessible.checkable: true
    Accessible.checked: checked

    indicator: Rectangle {
        id: indicator
        implicitWidth: control.indicatorSize
        implicitHeight: control.indicatorSize
        x: control.leftPadding
        y: control.topPadding + (control.availableHeight - height) / 2
        radius: 4
        color: control.checkState === Qt.Unchecked ? control.boxColor : control.selectedColor
        border.width: control.visualFocus ? 2 : 1
        border.color: control.visualFocus ? WaterRouge.focusColor : (control.checkState === Qt.Unchecked ? WaterRouge.borderColor : control.selectedColor)
        Text {
            anchors.centerIn: parent
            text: control.checkState === Qt.PartiallyChecked ? "−" : "✓"
            visible: control.checkState !== Qt.Unchecked
            color: "white"
            font: Fonts.font(Math.round(18 * WaterRouge.textScale), Font.DemiBold)
            Accessible.ignored: true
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
