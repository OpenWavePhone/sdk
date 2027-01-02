#!/bin/bash
# run-qml-tests.sh: the tests in this folder with the controls of this source tree. QMLTESTRUNNER names another qmltestrunner than the SDK's.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
sdk=$here/../..
work=$(mktemp -d)
trap 'rm -rf "${work:?}"' EXIT
module() { mkdir -p "$work/OpenWave/$1"; cat > "$work/OpenWave/$1/qmldir"; } # NAME: the text is its qmldir

controls=(WRButton WRSwitch WRCheckBox WRRadioButton WRTextField WRSlider WRComboBox WRDropdown WRListItem WRProgressBar
    WRMove WRFade WRColorFade WRUnfold)
{ echo "module OpenWave.Controls"; printf '%s 1.0 %s.qml\n' $(printf '%s\n' "${controls[@]}" | sed 'p'); } | module Controls
for name in "${controls[@]}"; do cp "$sdk/libopenwave-controls/$name.qml" "$work/OpenWave/Controls"; done

module Application <<'END'
module OpenWave.Application
singleton Application 1.0 Application.qml
WRApplicationWindow 1.0 WRApplicationWindow.qml
END
cp "$sdk"/libopenwave-application/{Application,WRApplicationWindow}.qml "$work/OpenWave/Application"

# The user's theme and fonts come from C++ in the real ones.
module Theme <<'END'
module OpenWave.Theme
singleton Theme 1.0 Theme.qml
singleton WaterRouge 1.0 WaterRouge.qml
singleton WRMotion 1.0 WRMotion.qml
END
cp "$sdk"/libopenwave-theme/{WaterRouge,WRMotion}.qml "$work/OpenWave/Theme"
cat > "$work/OpenWave/Theme/Theme.qml" <<'END'
pragma Singleton
import QtQuick
QtObject {
    property string palette: "ocean"
    readonly property color accentColor: palette === "violet" ? "#a783ed" : "#00b7f0"
    readonly property color secondaryAccentColor: "#31a9c2"
    readonly property color highlightColor: accentColor
    readonly property color pressedColor: "#087da0"
    readonly property color focusColor: "#55c8e8"
    readonly property color selectionColor: "#3b91a6"
    readonly property color textColor: "#202124"
    readonly property color secondaryTextColor: "#666a70"
    readonly property color disabledTextColor: "#96999e"
    readonly property color surfaceColor: "#dedede"
    readonly property color raisedSurfaceColor: "#f4f4f4"
    readonly property color neutralColor: "#d1d1d1"
    readonly property color borderColor: "#b9bbc0"
    readonly property color switchOffTrackColor: "#c4c4c7"
    readonly property string fontFamily: "Source Sans Pro"
    readonly property var availablePalettes: ["ocean", "violet"]
    readonly property real cornerRadiusSmall: 8
    readonly property real cornerRadiusMedium: 14
    readonly property real cornerRadiusLarge: 22
    readonly property real controlHeight: 52
    readonly property int motionDurationShort: 120
    readonly property int motionDurationMedium: 220
    property bool reducedMotion: false
    function selectPalette(value) { palette = value; return true }
}
END
module Fonts <<'END'
module OpenWave.Fonts
singleton Fonts 1.0 Fonts.qml
END
cat > "$work/OpenWave/Fonts/Fonts.qml" <<'END'
pragma Singleton
import QtQuick
QtObject {
    readonly property string family: "Sans Serif"
    readonly property font defaultFont: Qt.font({family: family, pixelSize: 17})
    function font(size, weight, italic, family) {
        return Qt.font({family: family || "Sans Serif", pixelSize: size, weight: weight, italic: !!italic})
    }
}
END
QT_QPA_PLATFORM=offscreen QML2_IMPORT_PATH=$work "${QMLTESTRUNNER:-$sdk/../../toolchain/bin/qmltestrunner}" -input "$here"
