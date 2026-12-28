import QtQuick
import QtQuick.Window
import QtQuick.Controls
import QtTest
import OpenWave.Controls 1.0
import OpenWave.Theme 1.0
import OpenWave.Application 1.0 as OpenWaveApp

TestCase {
    id: testCase
    name: "WaterRougeControls"
    when: windowShown

    Window {
        id: testWindow
        visible: true
        width: 520
        height: 560
        color: "white"
    }

    Component { id: buttonComponent; WRButton { text: "Continue" } }
    Component { id: switchComponent; WRSwitch { text: "Wi-Fi" } }
    Component { id: checkComponent; WRCheckBox { text: "Accept" } }
    Component { id: radioComponent; WRRadioButton { text: "Choice" } }
    Component { id: fieldComponent; WRTextField { accessibleLabel: "Email"; placeholderText: "Email"; fontPixelSize: 40; fontWeight: Font.Light; fontFamily: "Source Sans Pro" } }
    Component { id: applicationWindowComponent; OpenWaveApp.WRApplicationWindow { visible: false; width: 128; height: 128 } }
    Component { id: sliderComponent; WRSlider { from: 0; to: 10; value: 4; stepSize: 1; accessibleLabel: "Zoom" } }
    Component { id: comboComponent; WRComboBox { model: ["Ocean", "Violet"]; currentIndex: 0 } }
    Component { id: listItemComponent; WRListItem { heading: "Appearance"; detail: "Color palette" } }
    Component { id: progressComponent; WRProgressBar { from: 0; to: 10; value: 6 } }
    SignalSpy { id: clickSpy; signalName: "clicked" }
    ButtonGroup { id: radioGroup }
    Component { id: firstRadioComponent; WRRadioButton { text: "First"; ButtonGroup.group: radioGroup } }
    Component { id: secondRadioComponent; WRRadioButton { text: "Second"; ButtonGroup.group: radioGroup } }

    function test_buttonPointerAndFocusPolicy() {
        const button = createTemporaryObject(buttonComponent, testWindow.contentItem, {x: 20, y: 20})
        verify(button !== null)
        compare(button.Accessible.name, "Continue")
        clickSpy.target = button
        clickSpy.clear()
        mouseClick(button)
        compare(clickSpy.count, 1)
        compare(button.focusPolicy, Qt.StrongFocus)
    }

    function test_switchToggleAndCustomTracks() {
        const control = createTemporaryObject(switchComponent, testWindow.contentItem, {x: 20, y: 90})
        verify(control !== null)
        compare(control.checked, false)
        control.onTrackColor = "#6864ff"
        mouseClick(control, control.width / 2, control.height / 2)
        tryCompare(control, "checked", true)
        compare(control.onTrackColor.toString(), "#6864ff")
    }

    function test_checkboxStatesAndActivation() {
        const control = createTemporaryObject(checkComponent, testWindow.contentItem, {x: 20, y: 160})
        verify(control !== null)
        compare(control.Accessible.checkable, true)
        mouseClick(control, control.width / 2, control.height / 2)
        tryCompare(control, "checked", true)
        control.tristate = true
        control.checkState = Qt.PartiallyChecked
        compare(control.checkState, Qt.PartiallyChecked)
    }

    function test_radioButtonKeyboardAndGroup() {
        const first = createTemporaryObject(firstRadioComponent, testWindow.contentItem, {x: 20, y: 230})
        const second = createTemporaryObject(secondRadioComponent, testWindow.contentItem, {x: 20, y: 290})
        mouseClick(first, first.width / 2, first.height / 2)
        tryCompare(first, "checked", true)
        mouseClick(second, second.width / 2, second.height / 2)
        tryCompare(second, "checked", true)
        compare(first.checked, false)
    }

    function test_textFieldAccessibilityPasswordAndError() {
        const control = createTemporaryObject(fieldComponent, testWindow.contentItem, {x: 20, y: 360})
        verify(control !== null)
        compare(control.Accessible.name, "Email")
        compare(control.font.pixelSize, 40)
        compare(control.font.weight, Font.Light)
        compare(control.font.family, "Source Sans Pro")
        control.echoMode = TextInput.Password
        compare(control.echoMode, TextInput.Password)
        control.error = true
        control.errorText = "Required"
        compare(control.Accessible.description, "Required")
        compare(control.focusPolicy, Qt.StrongFocus)
    }

    function test_applicationWindowScaleAndDefaults() {
        const applicationWindow = createTemporaryObject(applicationWindowComponent, testWindow.contentItem)
        verify(applicationWindow !== null)
        verify(applicationWindow.displayScale > 0)
        compare(applicationWindow.uiScale, applicationWindow.displayScale * applicationWindow.textScale)
        verify(applicationWindow.applicationFont.pixelSize > 0)
    }

    function test_sliderValueAndAccessibility() {
        const control = createTemporaryObject(sliderComponent, testWindow.contentItem, {x: 20, y: 410})
        verify(control !== null)
        compare(control.Accessible.name, "Zoom")
        control.increase()
        compare(control.value, 5)
        compare(control.focusPolicy, Qt.StrongFocus)
        control.value = 6
        compare(control.value, 6)
    }

    function test_comboBoxSelectionAndFocus() {
        const control = createTemporaryObject(comboComponent, testWindow.contentItem, {x: 20, y: 470})
        verify(control !== null)
        compare(control.displayText, "Ocean")
        mouseClick(control, control.width / 2, control.height / 2)
        tryCompare(control.popup, "visible", true)
        compare(control.popup.contentItem.count, 2)
        wait(50)
        const secondOption = control.popup.contentItem.itemAtIndex(1)
        verify(secondOption !== null)
        mouseClick(secondOption, secondOption.width / 2, secondOption.height / 2)
        tryCompare(control, "currentIndex", 1)
        compare(control.displayText, "Violet")
    }

    function test_listItemOptionalIcon() {
        const control = createTemporaryObject(listItemComponent, testWindow.contentItem, {width: 320})
        verify(control !== null)
        const row = control.contentItem
        const icon = row.children[0]
        const labels = row.children[1]
        row.forceLayout()
        compare(labels.x, 0)
        const fullWidth = labels.width

        control.iconSource = "data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' width='30' height='30'%3E%3Ccircle cx='15' cy='15' r='12'/%3E%3C/svg%3E"
        row.forceLayout()
        verify(icon.visible)
        compare(labels.x, icon.width + row.spacing)
        compare(labels.width, fullWidth - labels.x)

        control.iconSource = ""
        row.forceLayout()
        compare(labels.x, 0)
        compare(labels.width, fullWidth)
    }

    function test_listItemActivationAndAccessibility() {
        const control = createTemporaryObject(listItemComponent, testWindow.contentItem, {x: 20, y: 520})
        verify(control !== null)
        compare(control.Accessible.name, "Appearance, Color palette")
        clickSpy.target = control
        clickSpy.clear()
        mouseClick(control)
        compare(clickSpy.count, 1)
    }

    function test_progressBarValueAndThemeColors() {
        const control = createTemporaryObject(progressComponent, testWindow.contentItem, {x: 260, y: 520})
        verify(control !== null)
        compare(control.value, 6)
        compare(control.activeColor.toString(), WaterRouge.accentColor.toString())
        control.activeColor = "#6864ff"
        compare(control.activeColor.toString(), "#6864ff")
    }

    function test_disabledStateUsesNeutralTokens() {
        const button = createTemporaryObject(buttonComponent, testWindow.contentItem, {x: 260, y: 20})
        button.enabled = false
        compare(button.contentItem.color.toString(), WaterRouge.disabledTextColor.toString())
        const field = createTemporaryObject(fieldComponent, testWindow.contentItem, {x: 260, y: 90})
        field.enabled = false
        compare(field.color.toString(), WaterRouge.disabledTextColor.toString())
    }

    function test_runtimeThemeAndScaleBinding() {
        const button = createTemporaryObject(buttonComponent, testWindow.contentItem, {x: 20, y: 450})
        const originalSize = button.contentItem.font.pixelSize
        const field = createTemporaryObject(fieldComponent, testWindow.contentItem, {x: 240, y: 450})
        WaterRouge.textScale = 1.3
        compare(button.contentItem.font.pixelSize, Math.round(17 * 1.3))
        compare(field.font.pixelSize, Math.round(40 * 1.3))
        WaterRouge.textScale = 5
        compare(WaterRouge.textScale, 2.0)
        WaterRouge.textScale = 0.2
        compare(WaterRouge.textScale, 0.8)
        WaterRouge.selectPalette("violet")
        const control = createTemporaryObject(switchComponent, testWindow.contentItem, {x: 240, y: 450})
        compare(control.onTrackColor.toString(), "#a783ed")
        WaterRouge.textScale = 1.0
        WaterRouge.selectPalette("ocean")
        verify(originalSize > 0)
    }
}
