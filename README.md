# OpenWave native SDK

This repository is the `userspace/sdk` submodule of
[openwave-os](https://github.com/OpenWavePhone/openwave-os). Build it from there: it uses
that repository's D-Bus interface files, CMake helpers and packaging tools.

## Sources

Each library the SDK builds has its own folder here:

| Folder | Component |
|---|---|
| `libopenwave-application` | `Application`; `OpenWave.Application` QML module |
| `libopenwave-application-data` | `ApplicationData` (headers only) |
| `libopenwave-application-services` | `ApplicationServices` (header only) |
| `libopenwave-applications` | `Applications` |
| [`libopenwave-camera`](libopenwave-camera/README.md) | `Camera`; `OpenWave.Camera` QML module |
| `libopenwave-connectivity` | `Connectivity` |
| [`libopenwave-contacts`](libopenwave-contacts/README.md) | `Contacts`; `OpenWave.Contacts` QML module |
| `libopenwave-controls` | `Controls`; `OpenWave.Controls` QML module |
| [`libopenwave-cover`](libopenwave-cover/README.md) | `Cover`; `OpenWave.Cover` QML module |
| `libopenwave-filechooser` | `FileChooser` |
| `libopenwave-fonts` | `Fonts`, with the font files |
| `libopenwave-identity` | `Identity` |
| `libopenwave-permissions` | `Permissions` |
| `libopenwave-prompts` | `Prompts` |
| `libopenwave-system-controls` | `SystemControls` |
| `libopenwave-theme` | `Theme`; `OpenWave.Theme` QML module |
| `libopenwave-time` | `Time` |
| `libopenwave-wallpaper` | `Wallpaper` |
| `libopenwave-xml` | `Xml` |

The packaging and project tools installed into `bin/` are not libraries; their
sources are in [`userspace/packer`](https://github.com/OpenWavePhone/openwave-os/tree/main/userspace/packer): `openwave-pack` and `sourcecreator`.

## Layout of an installed SDK

The SDK is independent of the deployable `rootfs/`. Copy this whole directory to
relocate it. Host development programs run on Linux x86_64; target libraries are
isolated by OpenWave target triple. The modified Clang/LLVM installation lives
directly in the shared prefix; it has been moved intact, without rebuilding it.

```text
toolchain/
  bin/                        Clang, LLVM, Qt tools, moc, rcc, qsb and patchelf
  include/                    LLVM, host Qt and OpenWave public headers
  lib/                        host LLVM/Qt libraries and compiler runtimes
  lib/cmake/OpenWaveSDK/       public API CMake package
  sysroot/<target-triple>/     target Qt, system and OpenWave client libraries
  cmake/                      target toolchain files
```

All development executables live directly in `bin/`. There are no separate
`clang/`, `qt/` or `openwave-api/` installations. `libexec` is a compatibility link
to `bin` for Qt's generated metadata. The repository's former `qt-host/` path
links to this shared prefix. Target libraries remain in the target sysroot so
host tools use the host Qt configuration and apps use OpenWave's Qt configuration.
The SDK has no links to development files outside this directory.

- `bin/`: modified Clang/LLVM and host Qt tools, including moc, rcc, qsb and
  qtwaylandscanner. `qmake` and `qt-cmake` compile OpenWave applications;
  `qmake-host6` retains the native host Qt configuration.
- `include/OpenWave/`: public C++ service client headers.
- `lib/cmake/OpenWaveSDK/`: relocatable API package and target-specific exports.
- `sysroot/x86_64-unknown-openwave/`: target C/C++ runtimes, dependency headers,
  libraries and package metadata, including the existing Qt 6.11.2 target
  installation in `usr/` and OpenWave API libraries in `usr/lib64/`.
  This is a compilation sysroot, never an image staging tree.

Compile an application with CMake and Ninja installed on the development host:

```sh
cmake -S /path/to/application -B /path/to/build -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE=/path/to/toolchain/cmake/openwave-x86_64.cmake \
  -DCMAKE_INSTALL_PREFIX=/usr
cmake --build /path/to/build
DESTDIR=/path/to/runtime-staging cmake --install /path/to/build
```

An application's CMakeLists can use:

```cmake
find_package(Qt6 6.10 REQUIRED COMPONENTS Quick)
find_package(OpenWaveSDK REQUIRED COMPONENTS Prompts FileChooser Applications)
qt_standard_project_setup(REQUIRES 6.10)
qt_add_executable(myapp main.cpp)
target_link_libraries(myapp PRIVATE Qt6::Quick
    OpenWave::Prompts OpenWave::FileChooser OpenWave::Applications)
# openwave_install_bundle() (cmake/OpenWaveBundle.cmake) sets the RUNPATH of a bundled application:
# the bundle's absolute lib and lib64 directories, then /usr. Not $ORIGIN: confined applications
# run in glibc's secure-execution mode, which ignores it.
```

Use headers such as `<OpenWave/OpenWavePromptClient.h>`. Available components:

| Component | Public client | Runtime service |
|---|---|---|
| Prompts | OpenWavePromptClient | promptd; Shell renders prompts |
| FileChooser | OpenWavePortals, PortalGrant | openwave-portal; Shell renders chooser |
| Applications | OpenWaveApplications, ApplicationChannel | Ocean Launcher and per-process channels |
| Wallpaper | WallpaperClient | wallpaperagentd |
| Time | TimeBackend | timed |
| Connectivity | ConnectivityBackend | connectivityd |
| SystemControls | QuickMenuBackend | audiod, connectivityd, backlight devices |
| ApplicationData | application-data.h, preferences.h | Existing per-user data conventions |
| Xml | OpenWaveXml.h | Local XML parsing with libxml2; external D-Bus interface files |
| Fonts | FontManager.h; `OpenWave.Fonts` QML module | Shared system fonts and Qt's font database |

These are the existing asynchronous clients, not mock services. File chooser
results grant file descriptors; callers should use PortalGrant rather than
assuming arbitrary filesystem access. Application launching accepts the installed
launcher app IDs; the launcher currently manages Files, Browser and Settings.
Graceful termination uses `request(instanceAddress(pid), {{"command", "quit"}}, ...)`
for applications that implement that channel. This does not claim a general
installation or permissions API. The process renderer API is reserved for the
supervised Shell and retains its existing authorization checks.

`OpenWavePromptClient::passwordInput(title, body, options)` requests a masked
native prompt with a small Show/Hide password control at the bottom left.
It accepts the usual text-input bounds and labels and returns through `finished`.
Set `allowPasswordReveal=false` to disable revealing. `ConnectivityBackend`
also exposes `forgetWifi(ssid)` for removing a saved Wi-Fi profile; applications
should obtain confirmation through `promptd` before calling it.

`multiTextInput(title, body, textBoxes, options)` asks for two to six texts at once and returns through
`fieldsFinished`. A single text box is refused: that is what `textInput` and `passwordInput` are for. The options of a
box are described in `userspace/daemons/promptd/README.md`.

### Dropdown menus

`WRDropdown` is the dropdown menu of the system. It hangs on the lower edge of its `trigger`, so give it an item that
ends with the line under the title or field. The menu rolls out from behind that line, and everything but the trigger
goes dark. Without room below, it rolls out upwards, and a list that is too long can be scrolled.

```qml
WRDropdown {
    id: menu
    trigger: header
    rows: [
        {key: "notes", text: qsTr("Notes"), chosen: true},
        {key: "diary", text: qsTr("Diary"), chosen: false},
        "-",
        {key: "settings", text: qsTr("Settings"), rows: [
            {key: "rename", text: qsTr("Rename")},
            {key: "delete", text: qsTr("Delete"), danger: true}
        ]}
    ]
    onPicked: key => root.choose(key)
}
```

`menu.open()` opens it. A row needs a `key` and a `text`; `"-"` is a divider. The rest is optional:

| In a row | For |
| --- | --- |
| `glyph` | An icon: an SVG path in a square of 48. `accent` gives it the accent colour |
| `swatch` | A round sample of a colour |
| `chosen` | One of several choices. The tick moves to the new row before the menu closes |
| `rows` | A second page that slides in. `title` is its first line, which leads back |
| `danger` | Something that can't be undone |
| `enabled` | `false`: can be seen, but not picked |

Call `menu.back()` first when the back button is pressed; it returns `false` if no menu was open. `menu.progress` goes
from 0 to 1 while the menu opens, for an arrow that turns with it (`rotation: 180 * menu.progress`). `menuWidth` is for
a trigger that is narrower than its menu, such as a button in a corner.

### Motion

Apps don't choose their own durations and curves. `OpenWave.Controls` has the animations of the system, and they can be
used wherever Qt takes an animation: in a `Behavior`, in a `Transition` or on their own.

| Element | For |
| --- | --- |
| `WRMove` | Something moves, turns or grows |
| `WRFade` | Something appears, disappears or gives way to something else |
| `WRColorFade` | One colour turns into another |
| `WRUnfold` | A panel unfolds from its middle and collapses again, like the system's prompts |

```qml
import OpenWave.Controls 1.0

Behavior on x { WRMove {} }
Behavior on opacity { WRFade { leaving: !sheet.open } }
```

`quick` is for small things, `slow` for what crosses the whole screen, and `leaving` for what goes away. `WRMove` also has
`popping`, which goes a little too far and comes back. All of them stop moving when the user has turned on reduced motion;
`reduceMotion` overrides that. The values are in `WRMotion` (`OpenWave.Theme`), with the arithmetic for what follows a finger.

The OS installs the corresponding `libopenwave-*.so.0` libraries in `/usr/lib64`.
SDK include paths are never runtime paths. Services continue using their existing
D-Bus policies, ownership checks and on-device directories.
The CMake package exposes the public headers through a relative `OpenWave` link
in the target sysroot's include directory. This keeps host Qt headers out of
target applications' include search paths while retaining one public header copy.

For Meson, regenerate machine files after moving the SDK:

```sh
/path/to/toolchain/cmake/cross-files.sh
meson setup build source --cross-file /path/to/toolchain/cmake/openwave-x86_64.ini
```

ARM64 needs its own populated `sysroot/aarch64-unknown-openwave`, target Qt and API
libraries. The export script accepts `--target aarch64-unknown-openwave --source
/path/to/arm64-installation` and generates a separate CMake/Meson profile. It does
not manufacture an ARM64 sysroot from x86_64 files. The GN build can produce the ARM64
sysroot (see "ARM64" in `build/README.md`); no ARM64 SDK has been exported or tested yet.

SDK library sources are in `userspace/sdk/` in the OpenWave repository, with the CMake
package template in `userspace/sdk/cmake/`. SDK package metadata and headers are relocatable; re-exporting preserves
the original compiler and target Qt builds.

Recreate the complete SDK, including the public API libraries, from the repository:

```sh
scripts/openwave-tool export-sdk
```

This works even after deleting `toolchain/`. The exporter reinstalls the modified
compiler from `out/llvm-build` without rebuilding LLVM, restores compiler runtimes,
exports target dependencies from `out/legacy-fakeroot`, and builds/installs the API.
It reuses installed host Qt tools. If those were deleted, it recovers matching
Qt 6.11.2 from `third_party/qt6` using the original native feature configuration;
the reusable recovery build stays in `out/sdk-host-qt`. This first recovery takes
longer than copying an existing installation. Keep these source installations
and build caches if you want to recreate a deleted SDK.

To import existing installations instead, pass `--compiler-source /path/to/llvm`
and/or `--host-source /path/to/native-qt`. Host Qt must match the target Qt version.
`--compiler-build`, `--qt-source`, `--host-build`, `--source` and `--jobs` override
the recovery inputs. A failed stage stops export; success is reported only after
the OpenWave API has built and installed into this same shared prefix.
Host Qt recovery requires native development dependencies (including PNG,
OpenGL/EGL, GBM, DRM and zlib), CMake, Ninja and a native C++ compiler. A locally
staged native dependency prefix can be supplied with `--host-dependencies`;
OpenWave target libraries are never used to build host tools.

The Fonts component uses Source Sans Pro from the central system font directory.
Call `OpenWave::FontManager::initialize()` after constructing `QGuiApplication`,
link `OpenWave::Fonts`, and import `OpenWave.Fonts 1.0` in QML. Use
`font.family: Fonts.family` or `font: Fonts.font(28, Font.Light)`.
`Fonts.families` and `Fonts.styles(family)` expose Qt's live font catalog.
Embedded web content is not an SDK component: the web engine (WPE WebKit, GStreamer, libsoup) is
about 200 MB and is shipped inside the bundle that uses it, as the browser does. See
[Ocean Browser's web module](https://github.com/OpenWavePhone/openwave-os/blob/main/OceanLauncher/OceanBrowser/Web/README.md).
Pass `OpenWaveSDK_QML_IMPORT_PATH` as the `IMPORT_PATH` argument to
`qt_add_qml_module` so QML tooling can resolve the installed module.

`OpenWave::Permissions` exports `OpenWave::PermissionClient`, an asynchronous
permission API and Qt model. File Chooser grants remain the enforcement path;
a permission check by itself conveys no ambient access. See
[permissiond](https://github.com/OpenWavePhone/openwave-os/blob/main/userspace/permissiond/README.md) for supported permissions and trust rules.

`ApplicationsClient::createWebApp(name, url, callback)` installs an isolated
website shortcut through appd. The operation is restricted to the authenticated
leader of the installed Ocean Browser; other clients receive an authorization
error.

## License

LGPL-3.0, with the additional terms in [NOTICE](NOTICE): keep the attribution
"Based on OpenWave" and mark modified versions. The fonts are under the SIL Open
Font License.
