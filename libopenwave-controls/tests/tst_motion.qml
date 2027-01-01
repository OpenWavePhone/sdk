import QtQuick
import QtTest
import OpenWave.Controls 1.0
import OpenWave.Theme 1.0

TestCase {
    id: testCase
    name: "WaterRougeMotion"
    when: windowShown
    width: 200; height: 200

    Component { id: moveComponent; WRMove {} }
    Component { id: fadeComponent; WRFade {} }
    Component { id: colorComponent; WRColorFade {} }
    Component {
        id: panelComponent
        Rectangle {
            id: panel
            property bool away: false
            width: 20; height: 20
            x: away ? 100 : 0
            opacity: away ? 0 : 1
            color: away ? "red" : "blue"
            Behavior on x { WRMove { leaving: panel.away } }
            Behavior on opacity { WRFade {} }
            Behavior on color { WRColorFade { quick: true } }
        }
    }
    Component { id: unfoldComponent; WRUnfold {} }
    SignalSpy { id: openedSpy; signalName: "opened" }
    SignalSpy { id: closedSpy; signalName: "closed" }

    function init() { Theme.reducedMotion = false }
    function cleanup() { Theme.reducedMotion = false }

    function test_settleDurationStaysInsideItsLimits() {
        compare(WRMotion.settleDuration(0, 0), 180)
        compare(WRMotion.settleDuration(1, 0), WRMotion.slow)
        verify(WRMotion.settleDuration(0.5, 0) > 180 && WRMotion.settleDuration(0.5, 0) < WRMotion.slow)
        compare(WRMotion.settleDuration(2, 0), WRMotion.slow)
        compare(WRMotion.settleDuration(-1, 0), 180)
    }
    function test_aFastReleaseSettlesSooner() {
        verify(WRMotion.settleDuration(0.6, 4) < WRMotion.settleDuration(0.6, 0.2))
        compare(WRMotion.settleDuration(0.6, 100), 150)
        compare(WRMotion.settleDuration(0.6, 3), WRMotion.settleDuration(0.6, -3))
    }
    function test_projectionFollowsTheFinger() {
        verify(WRMotion.projected(0.3, 2) >= 0.5)
        verify(WRMotion.projected(0.7, -2) < 0.5)
        compare(WRMotion.projected(0.4, 0), 0.4)
        compare(WRMotion.duration(220, true), WRMotion.reducedFade)
        compare(WRMotion.duration(220, false), 220)
    }
    function test_theKindsOfMotion_data() {
        return [
            {tag: "move", component: moveComponent, set: {}, duration: 220, easing: Easing.OutCubic},
            {tag: "quick move", component: moveComponent, set: {quick: true}, duration: 120, easing: Easing.OutCubic},
            {tag: "slow move", component: moveComponent, set: {slow: true}, duration: 360, easing: Easing.InOutCubic},
            {tag: "leaving", component: moveComponent, set: {leaving: true}, duration: 160, easing: Easing.InCubic},
            {tag: "quickly leaving", component: moveComponent, set: {leaving: true, quick: true}, duration: 120, easing: Easing.InCubic},
            {tag: "popping", component: moveComponent, set: {popping: true}, duration: 220, easing: Easing.OutBack},
            {tag: "fade", component: fadeComponent, set: {}, duration: 220, easing: Easing.InOutQuad},
            {tag: "leaving fade", component: fadeComponent, set: {leaving: true}, duration: 160, easing: Easing.InOutQuad},
            {tag: "quick fade", component: fadeComponent, set: {quick: true}, duration: 120, easing: Easing.InOutQuad},
            {tag: "colour", component: colorComponent, set: {}, duration: 220, easing: Easing.InOutQuad},
            {tag: "quick colour", component: colorComponent, set: {quick: true}, duration: 120, easing: Easing.InOutQuad},
        ]
    }
    function test_theKindsOfMotion(data) {
        const animation = createTemporaryObject(data.component, testCase, data.set)
        compare(animation.duration, data.duration)
        compare(animation.easing.type, data.easing)
        Theme.reducedMotion = true
        compare(animation.duration, 0)
        animation.reduceMotion = false
        compare(animation.duration, data.duration)
    }
    function test_theyMoveWhatTheyAreWrittenOn() {
        const panel = createTemporaryObject(panelComponent, testCase)
        panel.away = true
        wait(60)
        verify(panel.x > 0 && panel.x < 100)
        verify(panel.opacity > 0 && panel.opacity < 1)
        tryCompare(panel, "x", 100)
        tryCompare(panel, "opacity", 0)
        compare(panel.color.toString(), "#ff0000")
        Theme.reducedMotion = true
        panel.away = false
        compare(panel.x, 0)
        compare(panel.opacity, 1)
        compare(panel.color.toString(), "#0000ff")
    }
    function test_unfolding() {
        const unfold = createTemporaryObject(unfoldComponent, testCase)
        openedSpy.target = unfold; closedSpy.target = unfold
        openedSpy.clear(); closedSpy.clear()
        unfold.open()
        wait(50)
        verify(unfold.verticalScale > unfold.closedScale && unfold.verticalScale < 1)
        openedSpy.wait(1000)
        compare(unfold.verticalScale, 1)
        compare(unfold.alpha, 1)
        unfold.close()
        closedSpy.wait(1000)
        compare(unfold.alpha, 0)
        compare(unfold.progress, unfold.closedScale)
        Theme.reducedMotion = true
        unfold.open()
        compare(unfold.verticalScale, 1)
        tryCompare(unfold, "alpha", 1, 300)
        compare(openedSpy.count, 2)
    }
}
