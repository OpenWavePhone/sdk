import QtQuick
import QtQuick.Controls
import OpenWave.Theme 1.0

ProgressBar {
    id: control

    property color activeColor: WaterRouge.accentColor
    property color trackColor: WaterRouge.neutralColor
    property int barHeight: 8
    onIndeterminateChanged: if (!indeterminate) progress.x = 0

    implicitWidth: 220
    implicitHeight: 24
    Accessible.role: Accessible.ProgressBar
    background: Rectangle {
        implicitHeight: control.barHeight
        radius: height / 2
        color: control.trackColor
    }
    contentItem: Item {
        implicitHeight: control.barHeight
        Rectangle {
            id: progress
            width: control.indeterminate ? parent.width * 0.38 : control.visualPosition * parent.width
            height: parent.height
            radius: height / 2
            color: control.activeColor
            x: 0
            NumberAnimation on x {
                running: control.indeterminate
                from: -progress.width
                to: progress.parent ? progress.parent.width : 0
                duration: 1200
                loops: Animation.Infinite
            }
        }
    }
}
