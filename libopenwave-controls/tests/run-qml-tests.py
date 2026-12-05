#!/usr/bin/env python3
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[4]
SDK = ROOT / "toolchain"
CONTROLS = Path(__file__).resolve().parents[1]
RUNNER = SDK / "bin/qmltestrunner"

def write(path, text):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text)

with tempfile.TemporaryDirectory(prefix="openwave-water-rouge-") as temp:
    imports = Path(temp) / "imports/OpenWave"
    controls = imports / "Controls"
    theme = imports / "Theme"
    fonts = imports / "Fonts"
    application = imports / "Application"
    controls.mkdir(parents=True)
    application.mkdir(parents=True)
    control_names = ("WRButton", "WRSwitch", "WRCheckBox", "WRRadioButton", "WRTextField",
                     "WRSlider", "WRComboBox", "WRListItem", "WRProgressBar")
    for name in control_names:
        shutil.copy2(CONTROLS / f"{name}.qml", controls / f"{name}.qml")
    write(controls / "qmldir", "module OpenWave.Controls\n" + "\n".join(
        f"{type_name} 1.0 {type_name}.qml" for type_name in control_names) + "\n")
    write(theme / "qmldir", "module OpenWave.Theme\nsingleton Theme 1.0 Theme.qml\nsingleton WaterRouge 1.0 WaterRouge.qml\n")
    shutil.copy2(ROOT / "userspace/sdk/libopenwave-theme/WaterRouge.qml", theme / "WaterRouge.qml")
    write(theme / "Theme.qml", """pragma Singleton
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
    readonly property int motionDurationShort: 140
    readonly property int motionDurationMedium: 200
    readonly property bool reducedMotion: false
    function selectPalette(value) { palette = value; return true }
}
""")
    write(fonts / "qmldir", "module OpenWave.Fonts\nsingleton Fonts 1.0 Fonts.qml\n")
    write(fonts / "Fonts.qml", """pragma Singleton
import QtQuick
QtObject {
    readonly property string family: "Sans Serif"
    readonly property font defaultFont: Qt.font({family: family, pixelSize: 17})
    function font(size, weight, italic, family) {
        return Qt.font({family: family || "Sans Serif", pixelSize: size, weight: weight, italic: !!italic})
    }
}
""")
    write(application / "qmldir", "module OpenWave.Application\nsingleton Application 1.0 Application.qml\nWRApplicationWindow 1.0 WRApplicationWindow.qml\n")
    shutil.copy2(ROOT / "userspace/sdk/libopenwave-application/Application.qml", application / "Application.qml")
    shutil.copy2(ROOT / "userspace/sdk/libopenwave-application/WRApplicationWindow.qml", application / "WRApplicationWindow.qml")
    env = os.environ.copy()
    env["QT_QPA_PLATFORM"] = "offscreen"
    env["QML2_IMPORT_PATH"] = str(imports.parent)
    subprocess.run([str(RUNNER), "-input", str(CONTROLS / "tests/tst_controls.qml")],
                   check=True, env=env)
