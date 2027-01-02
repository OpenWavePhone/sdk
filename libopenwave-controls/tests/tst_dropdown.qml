import QtQuick
import QtQuick.Controls
import QtTest
import OpenWave.Controls 1.0
import OpenWave.Theme 1.0

// The dropdown hangs on the line under its trigger.
TestCase {
    id: testCase
    name: "WaterRougeDropdown"
    when: windowShown
    width: 768; height: 1200
    visible: true

    property bool pictures: false // true: saves what it looks like into the folder the tests were started from

    Rectangle { anchors.fill: parent; color: "#1d2a30" }
    Item {
        id: app
        property alias trigger: header
        transformOrigin: Item.TopLeft
        width: 768
        Item {
            id: header
            x: 40; y: 100; width: 688; height: 68
            Text { x: 16; text: "Personal"; color: "white"; font.pixelSize: 50; font.weight: Font.Light }
            Rectangle { y: parent.height - 2; width: parent.width; height: 2; color: "#bcd0d4" }
        }
        Item { id: corner; x: 660; y: 20; width: 64; height: 64 }
    }

    readonly property var vaults: [
        {key: "personal", text: "Personal", chosen: true},
        {key: "work", text: "Work", chosen: false},
        {key: "new", text: "New vault", glyph: "M 24 8 V 40 M 8 24 H 40", accent: true},
        "-",
        {key: "settings", text: "Vault settings", title: "Personal", rows: [
            {key: "rename", text: "Rename"},
            {key: "delete", text: "Delete this vault", danger: true}
        ]},
        {key: "off", text: "Not now", enabled: false}
    ]
    Component { id: dropdown; WRDropdown { objectName: "menu"; trigger: header; rows: testCase.vaults } }
    Component {
        id: turning
        Window {
            id: turned
            readonly property bool sideways: width > height
            property alias menu: turnedMenu
            width: 500; height: 1000; visible: true
            Item {
                scale: turned.sideways ? 0.8 : 1; transformOrigin: Item.TopLeft
                Item { id: turnedTrigger; x: turned.sideways ? 62.5 : 20; y: 10; width: turned.sideways ? 562.5 : 460; height: 65 }
            }
            WRDropdown { id: turnedMenu; objectName: "menu"; trigger: turnedTrigger; rows: testCase.vaults }
        }
    }
    SignalSpy { id: picks; signalName: "picked" }
    SignalSpy { id: closings; signalName: "closed" }

    function make(properties) {
        const menu = createTemporaryObject(dropdown, testCase, properties || {})
        verify(menu !== null)
        picks.target = menu; picks.clear()
        closings.target = menu; closings.clear()
        return menu
    }
    function show(menu) {
        menu.open()
        tryCompare(menu, "opened", true)
        compare(menu.progress, 1)
        wait(30)
    }
    function part(menu, name) {
        const found = findChild(menu.contentItem, name)
        verify(found !== null, name)
        return found
    }
    function save(name) {
        if (pictures)
            grabImage(testCase.parent).save("dropdown-" + name + ".png")
    }
    function init() {
        app.scale = 1
        header.y = 100
        WaterRouge.textScale = 1
        testCase.Window.window.requestActivate() // another window may have had the keyboard
        tryCompare(testCase.Window.window, "active", true)
    }

    function test_hangs_on_the_line() {
        const menu = make()
        compare(menu.visible, false)
        show(menu)
        const sheet = part(menu, "menuSheet")
        const corner = sheet.mapToItem(testCase, 0, 0)
        compare(Math.round(corner.x), 40)
        compare(Math.round(corner.y), 168)
        compare(sheet.width, 688)
        compare(sheet.height, 24 + 5 * 84 + 14)
        compare(sheet.topLeftRadius, 0)
        compare(sheet.bottomLeftRadius, 36)
        verify(Qt.colorEqual(sheet.color, "#454e53"))
        compare(sheet.color.a, 1)
        compare(part(menu, "menuLine").opacity, 1)
        save("open")
        menu.close()
        tryCompare(menu, "visible", false)
        compare(menu.progress, 0)
    }

    function test_rolls_out_from_behind_the_line() {
        const menu = make()
        menu.open()
        tryVerify(() => menu.progress > 0.05)
        const sheet = part(menu, "menuSheet")
        if (menu.progress < 1)
            verify(sheet.y < 0)
        save("opening")
        tryCompare(menu, "opened", true)
        compare(sheet.y, 0)
        menu.close()
        tryVerify(() => menu.progress < 0.95)
        save("closing")
        tryCompare(menu, "visible", false)
    }

    function test_plain_row() {
        const menu = make()
        show(menu)
        mouseClick(part(menu, "menu_new"))
        compare(picks.count, 1)
        compare(picks.signalArguments[0][0], "new")
        tryCompare(closings, "count", 1)
    }

    function test_tick_moves_first() {
        const menu = make()
        show(menu)
        const tick = part(menu, "menuTick")
        const before = tick.y
        mouseClick(part(menu, "menu_work"))
        compare(picks.count, 0)
        mouseClick(part(menu, "menu_new")) // too late: the choice is made
        tryCompare(picks, "count", 1)
        compare(picks.signalArguments[0][0], "work")
        compare(tick.y, before + 84)
        tryCompare(closings, "count", 1)
        compare(picks.count, 1)
        // The app didn't take the choice over, so the tick is back when the menu opens again.
        show(menu)
        compare(part(menu, "menuTick").y, before)
    }

    function test_same_choice_only_closes() {
        const menu = make()
        show(menu)
        mouseClick(part(menu, "menu_personal"))
        tryCompare(closings, "count", 1)
        compare(picks.count, 0)
    }

    function test_second_page_and_back() {
        const menu = make()
        show(menu)
        mouseClick(part(menu, "menu_settings"))
        tryCompare(menu, "deep", 1)
        compare(part(menu, "menuSheet").height, 24 + 3 * 84 + 14)
        compare(part(menu, "menu_back").text, "Personal")
        save("page")
        mouseClick(part(menu, "menu_back"))
        tryCompare(menu, "deep", 0)
        compare(menu.opened, true)
        mouseClick(part(menu, "menu_settings"))
        tryCompare(menu, "deep", 1)
        compare(menu.back(), true)
        tryCompare(menu, "deep", 0)
        mouseClick(part(menu, "menu_settings"))
        tryCompare(menu, "deep", 1)
        mouseClick(part(menu, "menu_delete"))
        compare(picks.signalArguments[0][0], "delete")
        tryCompare(closings, "count", 1)
        show(menu) // starts with the first page again
        compare(menu.deep, 0)
        compare(menu.back(), true)
        tryCompare(closings, "count", 2)
        compare(menu.back(), false)
    }

    function test_row_that_is_off() {
        const menu = make()
        show(menu)
        mouseClick(part(menu, "menu_off"))
        wait(50)
        compare(picks.count, 0)
        compare(menu.opened, true)
    }

    function test_tap_outside_and_escape() {
        const menu = make()
        show(menu)
        mouseClick(testCase, 20, 1100)
        tryCompare(closings, "count", 1)
        show(menu)
        mouseClick(testCase, 200, 130) // the trigger itself
        tryCompare(closings, "count", 2)
        show(menu)
        mouseClick(part(menu, "menu_settings"))
        tryCompare(menu, "deep", 1)
        keyClick(Qt.Key_Escape)
        tryCompare(menu, "deep", 0)
        keyClick(Qt.Key_Escape)
        tryCompare(closings, "count", 3)
        compare(picks.count, 0)
    }

    function test_keyboard() {
        const menu = make()
        show(menu)
        keyClick(Qt.Key_Down)
        tryCompare(part(menu, "menu_personal"), "activeFocus", true)
        keyClick(Qt.Key_Down)
        keyClick(Qt.Key_Down)
        tryCompare(part(menu, "menu_new"), "activeFocus", true)
        keyClick(Qt.Key_Up)
        tryCompare(part(menu, "menu_work"), "activeFocus", true)
        keyClick(Qt.Key_Return)
        tryCompare(picks, "count", 1)
        compare(picks.signalArguments[0][0], "work")
    }

    function test_opens_upwards_without_room() {
        header.y = 1000
        const menu = make()
        show(menu)
        compare(menu.upwards, true)
        const sheet = part(menu, "menuSheet")
        compare(Math.round(sheet.mapToItem(testCase, 0, sheet.height).y), 1000)
        compare(sheet.topLeftRadius, 36)
        compare(sheet.bottomLeftRadius, 0)
        save("upwards")
        mouseClick(part(menu, "menu_new"))
        compare(picks.count, 1)
    }

    function test_long_list_scrolls() {
        const many = []
        for (let i = 0; i < 30; ++i)
            many.push({key: "row" + i, text: "Row " + i, chosen: i === 25})
        const menu = make({rows: many, rowHeight: 76})
        show(menu)
        compare(menu.upwards, false)
        const list = part(menu, "menuList")
        verify(list.interactive)
        verify(list.height <= testCase.height - 168 - 24)
        fuzzyCompare((list.height - 12) / 76 % 1, 0.5, 0.01) // the last one is cut in half
        verify(list.contentY > 0) // the chosen row is in sight
        const place = 12 + 25 * 76
        verify(place >= list.contentY && place + 76 <= list.contentY + list.height)
        save("long")
        const small = make({rows: many, rowHeight: 76, maximumHeight: 400})
        show(small)
        verify(part(small, "menuSheet").height <= 400)
    }

    function test_scaled_app() {
        app.scale = 0.5
        const menu = make()
        show(menu)
        const sheet = part(menu, "menuSheet")
        const start = sheet.mapToItem(testCase, 0, 0)
        const end = sheet.mapToItem(testCase, sheet.width, sheet.height)
        compare(Math.round(start.x), 20)
        compare(Math.round(start.y), 84)
        compare(Math.round(end.x - start.x), 344)
        compare(Math.round(end.y - start.y), 229)
        save("scaled")
    }

    function test_from_a_corner() {
        const menu = make({trigger: corner, menuWidth: 420})
        show(menu)
        const sheet = part(menu, "menuSheet")
        compare(Math.round(sheet.mapToItem(testCase, 0, 0).x), 304)
        compare(Math.round(sheet.mapToItem(testCase, 420, 0).x), 724)
        compare(Math.round(sheet.mapToItem(testCase, 0, 0).y), 84)
        save("corner")
    }

    function test_follows_when_the_screen_turns() {
        const window = createTemporaryObject(turning, testCase)
        const menu = window.menu
        menu.open()
        tryCompare(menu, "opened", true)
        window.width = 1000
        window.height = 500
        const sheet = part(menu, "menuSheet")
        const left = () => Math.round(sheet.mapToItem(null, 0, 0).x)
        const right = () => Math.round(sheet.mapToItem(null, sheet.width, 0).x)
        tryVerify(() => left() === 50 && right() === 500)
        verify(sheet.height <= (500 - 60) / 0.8)
    }

    function test_reduced_motion() {
        const menu = make({reduceMotion: true})
        menu.open()
        const sheet = part(menu, "menuSheet")
        compare(sheet.y, 0)
        tryCompare(menu, "opened", true)
        compare(menu.contentItem.opacity, 1)
        mouseClick(part(menu, "menu_settings"))
        compare(menu.deep, 1)
        menu.back()
        compare(menu.deep, 0)
        mouseClick(part(menu, "menu_work"))
        tryCompare(picks, "count", 1)
    }

    function test_large_text() {
        WaterRouge.textScale = 1.6
        const menu = make()
        show(menu)
        verify(part(menu, "menu_new").height > 84)
        save("large")
    }

    function test_rows_change_while_open() {
        const menu = make()
        show(menu)
        mouseClick(part(menu, "menu_settings"))
        tryCompare(menu, "deep", 1)
        menu.rows = [{key: "only", text: "Only"}]
        tryCompare(menu, "deep", 0)
        tryCompare(part(menu, "menuSheet"), "height", 24 + 84)
        menu.close()
        menu.rows = testCase.vaults // not before it is gone
        compare(menu.shown.length, 1)
        tryCompare(menu, "visible", false)
    }
}
