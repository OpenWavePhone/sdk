import QtQuick
import QtQuick.Controls
import QtQuick.Shapes
import OpenWave.Fonts 1.0
import OpenWave.Theme 1.0

// The system's dropdown menu. The line under `trigger` is its hinge: the menu rolls out from behind it, and everything
// but the trigger goes dark. Without room below, it rolls out upwards.
Popup {
    id: menu

    // What opens the menu. Its lower edge is the line that the menu hangs on.
    required property Item trigger
    // {key, text} and, if wanted: glyph (an SVG path in a square of 48), accent (the glyph in the accent color), swatch
    // (a color), chosen, danger, enabled, and rows for a second page, with title for its first line. "-" is a divider.
    property var rows: []
    // 0: as wide as the trigger. A narrower menu keeps to the side of the screen that the trigger is on.
    property real menuWidth: 0
    property real maximumHeight: Infinity
    property int rowHeight: 84
    property int textSize: 35
    property color sheetColor: "#454e53"
    property color accentColor: WaterRouge.accentColor
    property bool reduceMotion: WaterRouge.reducedMotion

    // 0 is closed and 1 open, for what turns or fades along with the menu, such as an arrow beside the line
    property real progress: 0
    readonly property bool upwards: place.upwards
    readonly property bool inside: deep > 0.5

    signal picked(var key)

    // For the back button: first the second page, then the menu. False if the menu wasn't there.
    function back() {
        if (!opening || choice.running)
            return visible
        if (inside)
            deep = 0
        else
            close()
        return true
    }

    // ---- what is shown. It stays as it was while the menu rolls up.
    property var shown: []
    property string page: ""
    property real deep: 0
    property bool opening: false
    readonly property var pageRow: shown.find(row => row !== "-" && row.key === page && row.rows) || null
    Behavior on deep { enabled: menu.progress > 0; WRMove { reduceMotion: menu.reduceMotion } }

    function refresh() {
        if (visible && opening) {
            shown = rows
            if (!pageRow)
                deep = 0
        }
    }
    function activate(list, row, index) {
        if (!opening || choice.running)
            return
        if (row.heading) {
            deep = 0
        } else if (row.rows) {
            page = row.key
            deep = 1
        } else if (row.chosen === undefined) {
            finish(row.key)
        } else if (row.chosen) {
            close()
        } else {
            choice.key = row.key
            choice.start()
            list.picked = index
        }
    }
    function finish(key) {
        close()
        picked(key)
    }
    // The tick arrives before the menu leaves.
    Timer {
        id: choice
        property var key
        interval: menu.reduceMotion ? 1 : WRMotion.fast + 70
        onTriggered: menu.finish(key)
    }

    onRowsChanged: refresh()
    onAboutToShow: {
        choice.stop()
        opening = true
        page = ""
        deep = 0
        first.picked = second.picked = -1
        shown = rows
        place.measure()
        first.reveal()
        second.contentY = 0
    }
    onAboutToHide: opening = false

    parent: Overlay.overlay
    x: 0; y: 0
    width: parent ? parent.width : 0
    height: parent ? parent.height : 0
    padding: 0; margins: -1
    modal: true; dim: false; focus: true
    closePolicy: Popup.NoAutoClose
    background: Item {}
    enter: Transition {
        WRMove { target: menu; property: "progress"; to: 1; reduceMotion: false; duration: WRMotion.duration(WRMotion.base, menu.reduceMotion) }
    }
    exit: Transition {
        WRMove { target: menu; property: "progress"; to: 0; leaving: true; reduceMotion: false; duration: WRMotion.duration(WRMotion.leave, menu.reduceMotion) }
    }

    component Glyph: Item {
        id: glyph
        property string path: ""
        property color color: "white"
        property real strokeWidth: 2.6
        Shape {
            width: 48; height: 48
            scale: Math.min(glyph.width, glyph.height) / 48
            transformOrigin: Item.TopLeft
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                strokeColor: glyph.color; strokeWidth: glyph.strokeWidth; fillColor: "transparent"
                capStyle: ShapePath.RoundCap; joinStyle: ShapePath.RoundJoin
                PathSvg { path: glyph.path }
            }
        }
    }

    component Shade: Rectangle { color: "black"; opacity: 0.58 * menu.progress }

    component Rows: Flickable {
        id: list
        property var entries: []
        property bool trailing: false    // the rows come a little after the sheet, the ones at its edge first
        property int picked: -1          // the row that the tick is on its way to
        readonly property int mark: picked >= 0 ? picked : entries.findIndex(row => row !== "-" && !!row.chosen)
        readonly property int rowSize: Math.max(menu.rowHeight, Math.round(menu.textSize * WaterRouge.textScale * 1.7))
        readonly property int spare: 14  // a divider's height
        readonly property real wanted: above(entries.length) + 24

        function above(index) {
            let y = 0
            for (let i = 0; i < index && i < entries.length; ++i)
                y += entries[i] === "-" ? spare : rowSize
            return y
        }

        function reveal() {
            const middle = 12 + above(mark) + rowSize / 2
            contentY = mark < 0 ? 0 : WRMotion.clamp(middle - height / 2, 0, Math.max(0, contentHeight - height))
        }

        contentHeight: wanted
        interactive: contentHeight > height
        clip: interactive
        boundsBehavior: Flickable.StopAtBounds

        Repeater {
            model: list.entries
            delegate: Item {
                id: cell
                required property var modelData
                required property int index
                readonly property bool divider: modelData === "-"
                readonly property int fromEdge: menu.upwards ? index : list.entries.length - 1 - index
                readonly property real lag: Math.min(3, fromEdge) * WRMotion.rowLag
                readonly property real arrival: !list.trailing || !menu.opening || menu.reduceMotion ? 1
                    : WRMotion.clamp((menu.progress - lag) / (1 - lag), 0, 1)
                x: 0; width: list.width
                y: 12 + list.above(index) - (menu.upwards ? -26 : 26) * (1 - arrival)
                height: divider ? list.spare : list.rowSize
                opacity: !list.trailing || !menu.opening || menu.reduceMotion ? 1 : Math.min(1, menu.progress / 0.9)

                Rectangle {
                    visible: cell.divider
                    x: 16; y: 4; width: parent.width - 32; height: 2
                    color: "#cbd5d8"; opacity: 0.4
                }
                AbstractButton {
                    id: button
                    readonly property var row: cell.divider ? ({}) : cell.modelData
                    objectName: cell.divider ? "" : menu.objectName + "_" + row.key
                    visible: !cell.divider
                    enabled: row.enabled !== false
                    opacity: enabled ? 1 : 0.45
                    x: 6; width: parent.width - 12; height: parent.height
                    leftPadding: 10; rightPadding: 10
                    focusPolicy: Qt.TabFocus
                    text: row.text || ""
                    Accessible.role: Accessible.MenuItem
                    Accessible.name: text
                    Accessible.checkable: row.chosen !== undefined
                    Accessible.checked: !!row.chosen
                    onClicked: menu.activate(list, row, cell.index)
                    Keys.onReturnPressed: click()
                    Keys.onEnterPressed: click()

                    background: Rectangle {
                        radius: 16
                        color: button.down ? "#24ffffff" : "transparent"
                        border.width: button.visualFocus ? 3 : 0
                        border.color: WaterRouge.focusColor
                    }
                    contentItem: Item {
                        readonly property real used: (leading.visible ? leading.width + 18 : 0) + (trail.visible ? 48 : 0)
                            + (button.row.chosen !== undefined ? 58 : 0)
                        Item {
                            id: leading
                            visible: !!button.row.glyph || !!button.row.swatch
                            width: button.row.glyph ? 40 : 30; height: width
                            anchors.verticalCenter: parent.verticalCenter
                            Glyph {
                                anchors.fill: parent
                                path: button.row.glyph || ""
                                color: button.row.accent ? menu.accentColor : label.color
                            }
                            Rectangle {
                                anchors.fill: parent; radius: width / 2
                                visible: !button.row.glyph
                                color: button.row.swatch || "transparent"
                            }
                        }
                        Text {
                            id: label
                            anchors.verticalCenter: parent.verticalCenter
                            x: leading.visible ? leading.width + 18 : 0
                            width: parent.width - parent.used
                            text: button.text
                            textFormat: Text.PlainText
                            elide: Text.ElideRight
                            color: button.row.danger ? "#ffb0b0" : "white"
                            font: Fonts.font(Math.round(menu.textSize * WaterRouge.textScale),
                                button.row.heading || (button.row.chosen !== undefined && list.mark === cell.index) ? Font.Normal : Font.Light)
                        }
                        Glyph {
                            id: trail
                            visible: !!button.row.rows
                            anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter
                            width: 30; height: 30
                            path: "M 18 8 L 33 24 L 18 40"
                            strokeWidth: 3.4; opacity: 0.6
                        }
                    }
                }
            }
        }
        // One tick for the whole list. It moves to the row that is picked.
        Glyph {
            objectName: menu.objectName + "Tick"
            visible: list.mark >= 0
            width: 40; height: 40
            x: list.width - width - 16
            y: 12 + list.above(list.mark) + (list.rowSize - height) / 2
            opacity: !list.trailing || !menu.opening || menu.reduceMotion ? 1 : Math.min(1, menu.progress / 0.9)
            path: "M 9 25 L 20 36 L 40 13"
            strokeWidth: 3.6; color: menu.accentColor
            Behavior on y { enabled: choice.running; WRMove { quick: true; reduceMotion: menu.reduceMotion } }
        }
    }

    contentItem: FocusScope {
        id: scene
        focus: true
        opacity: menu.reduceMotion ? menu.progress : 1
        onWidthChanged: if (menu.visible) Qt.callLater(place.measure)
        onHeightChanged: if (menu.visible) Qt.callLater(place.measure)

        Keys.onPressed: event => {
            if (event.key === Qt.Key_Escape || event.key === Qt.Key_Back) {
                menu.back()
                event.accepted = true
            } else if (event.key === Qt.Key_Down || event.key === Qt.Key_Up) {
                const from = scene.Window.activeFocusItem || scene
                const next = from.nextItemInFocusChain(event.key === Qt.Key_Down)
                if (next) next.forceActiveFocus(event.key === Qt.Key_Down ? Qt.TabFocusReason : Qt.BacktabFocusReason)
                event.accepted = true
            }
        }

        // Where the trigger is in the window, and how large the app draws its things
        QtObject {
            id: place
            property rect bright: Qt.rect(0, 0, 0, 0)
            property real unit: 1
            property bool upwards: false
            property real room: 0
            property real width: 0
            property real left: 0

            function measure() {
                const item = menu.trigger
                if (!item || item.width <= 0 || !menu.parent)
                    return
                const start = item.mapToItem(menu.parent, 0, 0)
                const end = item.mapToItem(menu.parent, item.width, item.height)
                unit = Math.max(0.01, (end.x - start.x) / item.width)
                const right = Math.round(end.x), bottom = Math.round(end.y)
                bright = Qt.rect(Math.round(start.x), Math.round(start.y), right - Math.round(start.x), bottom - Math.round(start.y))
                const below = (menu.parent.height - bottom) / unit - 24
                const ahead = bright.y / unit - 24
                const wish = Math.min(menu.maximumHeight, pages.tallest)
                upwards = wish > below && ahead > below
                room = Math.max(0, Math.min(menu.maximumHeight, upwards ? ahead : below))
                width = menu.menuWidth > 0 ? menu.menuWidth : bright.width / unit
                const extra = width - bright.width / unit
                left = extra > 0 && bright.x + bright.width / 2 > menu.parent.width / 2 ? -extra : 0
            }
        }

        MouseArea {
            objectName: menu.objectName + "Dismiss"
            anchors.fill: parent
            onClicked: if (!choice.running) menu.close()
            onWheel: wheel => { wheel.accepted = true }
        }
        Shade { width: parent.width; height: place.bright.y }
        Shade { y: place.bright.y; width: place.bright.x; height: place.bright.height }
        Shade { x: place.bright.x + place.bright.width; y: place.bright.y; width: Math.max(0, parent.width - x); height: place.bright.height }
        Shade { y: place.bright.y + place.bright.height; width: parent.width; height: Math.max(0, parent.height - y) }

        Item {
            x: place.bright.x
            y: place.upwards ? place.bright.y : place.bright.y + place.bright.height
            scale: place.unit
            transformOrigin: Item.TopLeft

            Item {
                id: slot
                clip: true
                x: place.left; y: place.upwards ? -height : 0
                width: place.width; height: pages.height

                Rectangle {
                    id: sheet
                    objectName: menu.objectName + "Sheet"
                    width: parent.width; height: parent.height
                    y: menu.reduceMotion ? 0 : (place.upwards ? 1 : -1) * height * (1 - menu.progress)
                    color: menu.sheetColor
                    border.width: 1; border.color: "#4dcbd5d8"
                    topLeftRadius: place.upwards ? 36 : 0; topRightRadius: topLeftRadius
                    bottomLeftRadius: place.upwards ? 0 : 36; bottomRightRadius: bottomLeftRadius
                    MouseArea { anchors.fill: parent }

                    Item {
                        id: pages
                        // A list that doesn't fit ends in the middle of a row, so that it is clear there is more.
                        function fitted(list) {
                            if (list.wanted <= place.room)
                                return list.wanted
                            const rows = Math.floor((place.room - 12) / list.rowSize - 0.5)
                            return rows < 1 ? place.room : 12 + (rows + 0.5) * list.rowSize
                        }
                        readonly property real tallest: Math.max(first.wanted, second.wanted)
                        height: fitted(first) + (fitted(second) - fitted(first)) * menu.deep
                        width: parent.width
                        x: -width * menu.deep

                        Rows {
                            id: first
                            objectName: menu.objectName + "List"
                            width: parent.width; height: pages.fitted(first)
                            entries: menu.shown
                            trailing: true
                            enabled: !menu.inside
                        }
                        Rows {
                            id: second
                            x: parent.width; width: parent.width; height: pages.fitted(second)
                            visible: menu.deep > 0
                            enabled: menu.inside
                            entries: menu.pageRow
                                ? [{key: "back", text: menu.pageRow.title || menu.pageRow.text, heading: true, glyph: "M 30 8 L 15 24 L 30 40"}, "-"]
                                    .concat(menu.pageRow.rows) : []
                        }
                    }
                }
            }
            Rectangle {
                objectName: menu.objectName + "Line"
                x: place.left; y: place.upwards ? -1 : -2
                width: place.width; height: 3
                color: menu.accentColor
                opacity: Math.min(1, menu.progress * 3)
            }
        }
    }
}
