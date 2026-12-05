import QtQuick
import QtQuick.Controls
import OpenWave.Theme 1.0
import OpenWave.Fonts 1.0

ComboBox {
    id: control

    property color menuColor: WaterRouge.raisedSurfaceColor
    property color itemTextColor: WaterRouge.textColor
    property bool reduceMotion: WaterRouge.reducedMotion
    property int fontPixelSize: 17

    implicitWidth: 240
    implicitHeight: Math.max(WaterRouge.controlHeight, label.implicitHeight + 24)
    leftPadding: 16
    rightPadding: 42
    focusPolicy: Qt.StrongFocus
    Accessible.role: Accessible.ComboBox

    contentItem: Text {
        id: label
        leftPadding: control.leftPadding
        rightPadding: control.rightPadding
        text: control.displayText
        textFormat: Text.PlainText
        color: control.enabled ? control.itemTextColor : WaterRouge.disabledTextColor
        font: Fonts.font(Math.round(control.fontPixelSize * WaterRouge.textScale), Font.Normal)
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }
    indicator: Text {
        x: control.width - width - 14
        y: (control.height - height) / 2
        text: control.popup.visible ? "⌃" : "⌄"
        color: control.enabled ? control.itemTextColor : WaterRouge.disabledTextColor
        font: Fonts.font(Math.round(22 * WaterRouge.textScale), Font.Light)
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
    }
    background: Rectangle {
        radius: WaterRouge.cornerRadiusMedium
        color: control.enabled ? WaterRouge.surfaceColor : WaterRouge.neutralColor
        border.width: control.visualFocus ? 2 : 1
        border.color: control.visualFocus ? WaterRouge.focusColor : WaterRouge.borderColor
    }
    popup: Popup {
        y: control.height + 4
        width: control.width
        implicitHeight: Math.min(contentItem.implicitHeight + topPadding + bottomPadding, 320)
        padding: 5
        clip: true
        enter: Transition {
            NumberAnimation { property: "opacity"; from: 0; to: 1; duration: control.reduceMotion ? 0 : WaterRouge.motionDurationShort }
        }
        exit: Transition {
            NumberAnimation { property: "opacity"; from: 1; to: 0; duration: control.reduceMotion ? 0 : WaterRouge.motionDurationShort }
        }
        contentItem: ListView {
            clip: true
            implicitHeight: contentHeight
            model: control.popup.visible ? control.model : null
            currentIndex: control.highlightedIndex
            delegate: ItemDelegate {
                required property int index
                width: ListView.view.width
                height: Math.max(48, label.implicitHeight + 18)
                text: control.textAt(index)
                highlighted: control.highlightedIndex === index
                Accessible.role: Accessible.ListItem
                onClicked: {
                    control.currentIndex = index
                    control.activated(index)
                    control.popup.close()
                }
                contentItem: Text {
                    text: parent.text
                    color: control.itemTextColor
                    font: Fonts.font(Math.round(control.fontPixelSize * WaterRouge.textScale), Font.Normal)
                    verticalAlignment: Text.AlignVCenter
                    elide: Text.ElideRight
                }
                background: Rectangle {
                    radius: WaterRouge.cornerRadiusSmall
                    color: parent.highlighted ? WaterRouge.selectionColor : "transparent"
                }
            }
            ScrollIndicator.vertical: ScrollIndicator { }
        }
        background: Rectangle {
            radius: WaterRouge.cornerRadiusMedium
            color: control.menuColor
            border.color: WaterRouge.borderColor
            border.width: 1
        }
    }
}
