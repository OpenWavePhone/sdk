import QtQuick
import QtQuick.Controls
import OpenWave.Theme 1.0
import OpenWave.Fonts 1.0

TextField {
    id: control

    property string accessibleLabel: ""
    property bool error: false
    property string errorText: ""
    property color fieldColor: WaterRouge.surfaceColor
    property int fontPixelSize: 17
    property int fontWeight: Font.Normal
    property string fontFamily: ""

    implicitWidth: 240
    implicitHeight: Math.max(WaterRouge.controlHeight, contentHeight + topPadding + bottomPadding)
    leftPadding: 16
    rightPadding: 16
    topPadding: 12
    bottomPadding: 12
    selectByMouse: true
    focusPolicy: Qt.StrongFocus
    Accessible.name: accessibleLabel.length ? accessibleLabel : placeholderText
    Accessible.description: error ? errorText : ""
    Accessible.role: Accessible.EditableText

    color: control.enabled ? WaterRouge.textColor : WaterRouge.disabledTextColor
    selectionColor: WaterRouge.selectionColor
    selectedTextColor: "white"
    placeholderTextColor: WaterRouge.secondaryTextColor
    font: Fonts.font(Math.round(control.fontPixelSize * WaterRouge.textScale), control.fontWeight, false, control.fontFamily)

    background: Rectangle {
        radius: WaterRouge.cornerRadiusSmall
        color: control.enabled ? control.fieldColor : WaterRouge.neutralColor
        border.width: control.error || control.visualFocus ? 2 : 1
        border.color: control.error ? "#df4545"
                     : control.visualFocus ? WaterRouge.focusColor
                     : WaterRouge.borderColor
    }
}
