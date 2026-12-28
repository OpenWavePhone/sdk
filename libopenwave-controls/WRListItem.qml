import QtQuick
import QtQuick.Controls
import OpenWave.Theme 1.0
import OpenWave.Fonts 1.0

AbstractButton {
    id: control

    property string heading: ""
    property string detail: ""
    property url iconSource
    property bool destructive: false
    property bool showChevron: true
    property color textColor: destructive ? "#df4545" : WaterRouge.textColor
    property color detailColor: WaterRouge.secondaryTextColor
    property int fontPixelSize: 17

    implicitWidth: 320
    implicitHeight: Math.max(64, content.implicitHeight + 20)
    leftPadding: 16
    rightPadding: 18
    focusPolicy: Qt.StrongFocus
    Accessible.name: detail.length ? heading + ", " + detail : heading
    Accessible.role: Accessible.Button

    contentItem: Row {
        id: content
        readonly property bool hasIcon: control.iconSource.toString().length > 0
        spacing: 14
        Image {
            visible: content.hasIcon
            source: control.iconSource
            sourceSize.width: 30
            sourceSize.height: 30
            width: visible ? 30 : 0
            height: visible ? 30 : 0
            anchors.verticalCenter: parent.verticalCenter
            fillMode: Image.PreserveAspectFit
        }
        Column {
            width: parent.width - (control.showChevron ? 26 : 0) - (content.hasIcon ? 44 : 0)
            anchors.verticalCenter: parent.verticalCenter
            spacing: 3
            Text {
                width: parent.width
                text: control.heading
                color: control.textColor
                font: Fonts.font(Math.round(control.fontPixelSize * WaterRouge.textScale), Font.Normal)
                elide: Text.ElideRight
            }
            Text {
                visible: control.detail.length > 0
                width: parent.width
                text: control.detail
                color: control.detailColor
                font: Fonts.font(Math.round(14 * WaterRouge.textScale), Font.Light)
                elide: Text.ElideRight
            }
        }
        Text {
            visible: control.showChevron
            text: control.mirrored ? "‹" : "›"
            color: WaterRouge.secondaryTextColor
            font: Fonts.font(Math.round(24 * WaterRouge.textScale), Font.Light)
            anchors.verticalCenter: parent.verticalCenter
        }
    }
    background: Rectangle {
        radius: WaterRouge.cornerRadiusSmall
        color: control.down ? WaterRouge.pressedColor : control.hovered ? WaterRouge.highlightColor : "transparent"
        border.width: control.visualFocus ? 2 : 0
        border.color: WaterRouge.focusColor
    }
}
