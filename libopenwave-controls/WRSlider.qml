import QtQuick
import QtQuick.Controls
import OpenWave.Theme 1.0
import OpenWave.Fonts 1.0

Slider {
    id: control

    property color activeTrackColor: WaterRouge.accentColor
    property color inactiveTrackColor: WaterRouge.neutralColor
    property color handleColor: WaterRouge.raisedSurfaceColor
    property bool reduceMotion: WaterRouge.reducedMotion
    property int fontPixelSize: 17
    property string accessibleLabel: ""

    implicitWidth: 220
    implicitHeight: 44
    focusPolicy: Qt.StrongFocus
    Accessible.role: Accessible.Slider
    Accessible.name: control.accessibleLabel.length ? control.accessibleLabel : control.value.toString()

    background: Item {
        x: control.leftPadding
        y: control.topPadding + (control.availableHeight - height) / 2
        width: control.availableWidth
        height: 6

        Rectangle {
            anchors.fill: parent
            radius: height / 2
            color: control.inactiveTrackColor
        }
        Rectangle {
            width: control.visualPosition * parent.width
            height: parent.height
            radius: height / 2
            color: control.activeTrackColor
            Behavior on width {
                NumberAnimation { duration: control.reduceMotion ? 0 : WaterRouge.motionDurationShort }
            }
        }
    }
    handle: Rectangle {
        x: control.leftPadding + control.visualPosition * (control.availableWidth - width)
        y: control.topPadding + (control.availableHeight - height) / 2
        width: control.pressed || control.visualFocus ? 30 : 26
        height: width
        radius: width / 2
        color: control.handleColor
        border.width: control.visualFocus ? 2 : 1
        border.color: control.visualFocus ? WaterRouge.focusColor : WaterRouge.borderColor
        Behavior on width {
            NumberAnimation { duration: control.reduceMotion ? 0 : WaterRouge.motionDurationShort }
        }
    }
}
