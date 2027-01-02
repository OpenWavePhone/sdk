cmake_minimum_required(VERSION 3.21)
project(OpenWaveSDK VERSION 0.1.0 LANGUAGES C CXX)
include(CMakePackageConfigHelpers)
set(CMAKE_AUTOMOC ON)
find_package(Qt6 6.10 REQUIRED COMPONENTS Core Gui Network Qml Quick)
qt_standard_project_setup(REQUIRES 6.10)
find_package(LibXml2 REQUIRED)
if(NOT OPENWAVE_TARGET_TRIPLE)
    set(OPENWAVE_TARGET_TRIPLE "${CMAKE_CXX_COMPILER_TARGET}")
endif()
if(NOT OPENWAVE_TARGET_TRIPLE)
    message(FATAL_ERROR "Specify OPENWAVE_TARGET_TRIPLE for this target SDK")
endif()
set(api_libdir "sysroot/${OPENWAVE_TARGET_TRIPLE}/usr/lib64")
set(api_cmakedir "lib/cmake/OpenWaveSDK/${OPENWAVE_TARGET_TRIPLE}")
set(api_configdir "lib/cmake/OpenWaveSDK")
set(api_includedir "sysroot/${OPENWAVE_TARGET_TRIPLE}/usr/include")
set(libraries "${CMAKE_CURRENT_SOURCE_DIR}")

add_library(openwave-xml SHARED "${libraries}/libopenwave-xml/OpenWaveXml.c")
add_library(OpenWave::Xml ALIAS openwave-xml)
set_target_properties(openwave-xml PROPERTIES VERSION ${PROJECT_VERSION} SOVERSION 0
    EXPORT_NAME Xml AUTOMOC OFF C_STANDARD 11 BUILD_WITH_INSTALL_RPATH TRUE
    INSTALL_RPATH "$ORIGIN;$ORIGIN/../lib;$ORIGIN/../lib64")
target_compile_options(openwave-xml PRIVATE -Wall -Wextra -Werror=implicit-function-declaration)
target_include_directories(openwave-xml PUBLIC
    "$<BUILD_INTERFACE:${libraries}/libopenwave-xml>"
    "$<BUILD_INTERFACE:${CMAKE_SYSROOT}/usr/include/glib-2.0>"
    "$<BUILD_INTERFACE:${CMAKE_SYSROOT}/usr/lib64/glib-2.0/include>"
    "$<INSTALL_INTERFACE:${api_includedir}>"
    "$<INSTALL_INTERFACE:${api_includedir}/glib-2.0>"
    "$<INSTALL_INTERFACE:sysroot/${OPENWAVE_TARGET_TRIPLE}/usr/lib64/glib-2.0/include>")
target_link_libraries(openwave-xml PUBLIC gio-2.0 gobject-2.0 glib-2.0 PRIVATE LibXml2::LibXml2)
install(TARGETS openwave-xml EXPORT OpenWaveSDKTargets LIBRARY DESTINATION "${api_libdir}")
install(FILES "${libraries}/libopenwave-xml/OpenWaveXml.h" DESTINATION include/OpenWave)
add_library(openwave-identity SHARED "${libraries}/libopenwave-identity/OpenWaveIdentity.c")
add_library(OpenWave::Identity ALIAS openwave-identity)
find_library(OPENWAVE_IDENTITY_SELINUX_LIBRARY NAMES selinux REQUIRED)
set_target_properties(openwave-identity PROPERTIES EXPORT_NAME Identity VERSION ${PROJECT_VERSION} SOVERSION 0 AUTOMOC OFF
    BUILD_WITH_INSTALL_RPATH TRUE INSTALL_RPATH "$ORIGIN;$ORIGIN/../lib;$ORIGIN/../lib64")
target_link_libraries(openwave-identity PUBLIC openwave-xml PRIVATE "${OPENWAVE_IDENTITY_SELINUX_LIBRARY}")
target_include_directories(openwave-identity PUBLIC "$<BUILD_INTERFACE:${libraries}/libopenwave-identity>")
install(TARGETS openwave-identity EXPORT OpenWaveSDKTargets LIBRARY DESTINATION "${api_libdir}")
install(FILES "${libraries}/libopenwave-identity/OpenWaveIdentity.h" DESTINATION include/OpenWave)
add_library(openwave-half SHARED "${libraries}/libopenwave-half/OpenWaveHalf.c"
    "${libraries}/libopenwave-half/half-common.c")
add_library(OpenWave::Half ALIAS openwave-half)
set_target_properties(openwave-half PROPERTIES EXPORT_NAME Half VERSION ${PROJECT_VERSION} SOVERSION 0 AUTOMOC OFF
    C_STANDARD 11 C_EXTENSIONS ON C_VISIBILITY_PRESET hidden BUILD_WITH_INSTALL_RPATH TRUE
    INSTALL_RPATH "$ORIGIN;$ORIGIN/../lib;$ORIGIN/../lib64"
    LINK_DEPENDS "${libraries}/libopenwave-half/half.map")
target_compile_options(openwave-half PRIVATE -Wall -Wextra -Werror)
target_include_directories(openwave-half PUBLIC
    "$<BUILD_INTERFACE:${libraries}/libopenwave-half/include>"
    "$<INSTALL_INTERFACE:include>")
target_include_directories(openwave-half PRIVATE
    "${CMAKE_SYSROOT}/usr/include/glib-2.0"
    "${CMAKE_SYSROOT}/usr/lib64/glib-2.0/include")
target_link_libraries(openwave-half PRIVATE openwave-identity gio-2.0 gobject-2.0 glib-2.0)
target_link_options(openwave-half PRIVATE "LINKER:--version-script=${libraries}/libopenwave-half/half.map")
install(TARGETS openwave-half EXPORT OpenWaveSDKTargets LIBRARY DESTINATION "${api_libdir}")
install(DIRECTORY "${libraries}/libopenwave-half/include/OpenWave/" DESTINATION include/OpenWave)
install(DIRECTORY "${libraries}/../dbus/interfaces/"
    DESTINATION "sysroot/${OPENWAVE_TARGET_TRIPLE}/usr/share/dbus-1/interfaces"
    FILES_MATCHING PATTERN "*.xml")

function(openwave_client component name)
    add_library(${name} SHARED ${ARGN})
    add_library(OpenWave::${component} ALIAS ${name})
    set_target_properties(${name} PROPERTIES VERSION ${PROJECT_VERSION} SOVERSION 0
        EXPORT_NAME ${component} BUILD_WITH_INSTALL_RPATH TRUE
        INSTALL_RPATH "$ORIGIN;$ORIGIN/../lib;$ORIGIN/../lib64")
    target_compile_features(${name} PUBLIC cxx_std_17)
    target_include_directories(${name} PUBLIC
        "$<INSTALL_INTERFACE:${api_includedir}>" "$<INSTALL_INTERFACE:${api_includedir}/OpenWave>")
    target_link_libraries(${name} PUBLIC Qt6::Core)
    install(TARGETS ${name} EXPORT OpenWaveSDKTargets
        LIBRARY DESTINATION "${api_libdir}" COMPONENT "${component}")
endfunction()
function(openwave_bus name)
    target_include_directories(${name} PRIVATE
        "${CMAKE_SYSROOT}/usr/include/glib-2.0"
        "${CMAKE_SYSROOT}/usr/lib64/glib-2.0/include")
    target_link_libraries(${name} PRIVATE gio-2.0 gobject-2.0 glib-2.0)
endfunction()
openwave_client(Fonts openwave-fonts
    "${libraries}/libopenwave-fonts/FontManager.cpp" "${libraries}/libopenwave-fonts/FontManager.h")
target_include_directories(openwave-fonts PUBLIC "$<BUILD_INTERFACE:${libraries}/libopenwave-fonts>")
target_link_libraries(openwave-fonts PUBLIC Qt6::Gui Qt6::Qml)
qt_add_qml_module(openwave-fonts
    URI OpenWave.Fonts VERSION 1.0
    OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/qml/OpenWave/Fonts")
set(api_qmldir "sysroot/${OPENWAVE_TARGET_TRIPLE}/usr/qml/OpenWave/Fonts")
set_target_properties(openwave-fontsplugin PROPERTIES BUILD_WITH_INSTALL_RPATH TRUE
    INSTALL_RPATH "$ORIGIN/../../../lib64;$ORIGIN/../../../lib")
install(TARGETS openwave-fontsplugin LIBRARY DESTINATION "${api_qmldir}")
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/qml/OpenWave/Fonts/qmldir"
    "${CMAKE_CURRENT_BINARY_DIR}/qml/OpenWave/Fonts/openwave-fonts.qmltypes"
    DESTINATION "${api_qmldir}")
install(FILES "${libraries}/libopenwave-fonts/FontManager.h" DESTINATION include/OpenWave)
install(DIRECTORY "${libraries}/libopenwave-fonts/assets/"
    DESTINATION "sysroot/${OPENWAVE_TARGET_TRIPLE}/usr/share/fonts/openwave/SourceSansPro"
    FILES_MATCHING PATTERN "*.otf")
install(FILES "${libraries}/libopenwave-fonts/assets/OFL.txt"
    DESTINATION "sysroot/${OPENWAVE_TARGET_TRIPLE}/usr/share/licenses/SourceSansPro")
function(openwave_qml_module component name path)
    set(sources)
    foreach(file IN LISTS ARGN)
        get_filename_component(alias "${file}" NAME)
        set_source_files_properties("${file}" PROPERTIES QT_RESOURCE_ALIAS "${alias}")
        list(APPEND sources "${file}")
    endforeach()
    qt_add_qml_module(${name}
        URI OpenWave.${component} VERSION 1.0
        OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/qml/${path}"
        IMPORT_PATH "${CMAKE_SYSROOT}/usr/qml"
        QML_FILES ${sources})
    set(qmldir "sysroot/${OPENWAVE_TARGET_TRIPLE}/usr/qml/${path}")
    set_target_properties(${name}plugin PROPERTIES BUILD_WITH_INSTALL_RPATH TRUE
        INSTALL_RPATH "$ORIGIN/../../../lib64;$ORIGIN/../../../lib")
    install(TARGETS ${name}plugin LIBRARY DESTINATION "${qmldir}")
    install(FILES "${CMAKE_CURRENT_BINARY_DIR}/qml/${path}/qmldir"
        "${CMAKE_CURRENT_BINARY_DIR}/qml/${path}/${name}.qmltypes" ${sources}
        DESTINATION "${qmldir}")
endfunction()

openwave_client(Theme openwave-theme
    "${libraries}/libopenwave-theme/ThemeManager.cpp" "${libraries}/libopenwave-theme/ThemeManager.h")
target_include_directories(openwave-theme PUBLIC "$<BUILD_INTERFACE:${libraries}/libopenwave-theme>")
target_link_libraries(openwave-theme PUBLIC Qt6::Gui Qt6::Qml)
set_source_files_properties("${libraries}/libopenwave-theme/WaterRouge.qml" "${libraries}/libopenwave-theme/WRMotion.qml"
    PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
openwave_qml_module(Theme openwave-theme OpenWave/Theme
    "${libraries}/libopenwave-theme/WaterRouge.qml"
    "${libraries}/libopenwave-theme/WRMotion.qml")
install(FILES "${libraries}/libopenwave-theme/ThemeManager.h" DESTINATION include/OpenWave)

openwave_client(Controls openwave-controls "${libraries}/libopenwave-controls/ControlsModule.cpp")
target_link_libraries(openwave-controls PUBLIC Qt6::Qml)
openwave_qml_module(Controls openwave-controls OpenWave/Controls
    "${libraries}/libopenwave-controls/WRButton.qml"
    "${libraries}/libopenwave-controls/WRSwitch.qml"
    "${libraries}/libopenwave-controls/WRCheckBox.qml"
    "${libraries}/libopenwave-controls/WRRadioButton.qml"
    "${libraries}/libopenwave-controls/WRTextField.qml"
    "${libraries}/libopenwave-controls/WRSlider.qml"
    "${libraries}/libopenwave-controls/WRComboBox.qml"
    "${libraries}/libopenwave-controls/WRDropdown.qml"
    "${libraries}/libopenwave-controls/WRProgressBar.qml"
    "${libraries}/libopenwave-controls/WRListItem.qml"
    "${libraries}/libopenwave-controls/WRMove.qml"
    "${libraries}/libopenwave-controls/WRFade.qml"
    "${libraries}/libopenwave-controls/WRColorFade.qml"
    "${libraries}/libopenwave-controls/WRUnfold.qml")

openwave_client(Application openwave-application
    "${libraries}/libopenwave-application/Application.cpp" "${libraries}/libopenwave-application/Application.h")
target_link_libraries(openwave-application PUBLIC openwave-fonts openwave-theme Qt6::Quick Qt6::Qml)
target_include_directories(openwave-application PUBLIC "$<BUILD_INTERFACE:${libraries}/libopenwave-application>")
set_source_files_properties("${libraries}/libopenwave-application/Application.qml" PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
openwave_qml_module(Application openwave-application OpenWave/Application
    "${libraries}/libopenwave-application/Application.qml"
    "${libraries}/libopenwave-application/WRApplicationWindow.qml")
install(FILES "${libraries}/libopenwave-application/Application.h" DESTINATION include/OpenWave)

openwave_client(Prompts openwave-prompts
    "${libraries}/libopenwave-prompts/OpenWavePromptClient.cpp"
    "${libraries}/libopenwave-prompts/OpenWavePromptClient.h"
    "${libraries}/libopenwave-prompts/PromptTransport.cpp"
    "${libraries}/libopenwave-prompts/PromptTransport.h"
    "${libraries}/libopenwave-prompts/PromptRendererBackend.cpp"
    "${libraries}/libopenwave-prompts/PromptRendererBackend.h")
openwave_bus(openwave-prompts)
target_link_libraries(openwave-prompts PRIVATE openwave-identity)
openwave_client(Permissions openwave-permissions
    "${libraries}/libopenwave-permissions/PermissionClient.cpp" "${libraries}/libopenwave-permissions/PermissionClient.h")
openwave_bus(openwave-permissions)
target_link_libraries(openwave-permissions PRIVATE openwave-identity)
install(FILES "${libraries}/libopenwave-permissions/PermissionClient.h" DESTINATION include/OpenWave)
openwave_client(Camera openwave-camera
    "${libraries}/libopenwave-camera/Camera.cpp" "${libraries}/libopenwave-camera/Camera.h"
    "${libraries}/libopenwave-camera/CameraView.cpp" "${libraries}/libopenwave-camera/CameraView.h")
openwave_bus(openwave-camera)
target_include_directories(openwave-camera PRIVATE "${CMAKE_SYSROOT}/usr/include/gio-unix-2.0" "${libraries}/libopenwave-permissions")
target_include_directories(openwave-camera PUBLIC "$<BUILD_INTERFACE:${libraries}/libopenwave-camera>")
target_link_libraries(openwave-camera PUBLIC Qt6::Qml Qt6::Quick PRIVATE openwave-identity openwave-permissions)
openwave_qml_module(Camera openwave-camera OpenWave/Camera)
install(FILES "${libraries}/libopenwave-camera/Camera.h" "${libraries}/libopenwave-camera/CameraView.h" DESTINATION include/OpenWave)
openwave_client(Contacts openwave-contacts
    "${libraries}/libopenwave-contacts/Contacts.cpp" "${libraries}/libopenwave-contacts/Contacts.h"
    "${libraries}/libopenwave-contacts/ContactsModel.cpp" "${libraries}/libopenwave-contacts/ContactsModel.h"
    "${libraries}/libopenwave-contacts/ContactsOrder.cpp" "${libraries}/libopenwave-contacts/ContactsOrder.h")
openwave_bus(openwave-contacts)
target_include_directories(openwave-contacts PRIVATE "${CMAKE_SYSROOT}/usr/include/gio-unix-2.0" "${libraries}/libopenwave-permissions")
target_include_directories(openwave-contacts PUBLIC "$<BUILD_INTERFACE:${libraries}/libopenwave-contacts>")
target_link_libraries(openwave-contacts PUBLIC Qt6::Qml Qt6::Quick PRIVATE openwave-identity openwave-permissions)
openwave_qml_module(Contacts openwave-contacts OpenWave/Contacts)
install(FILES "${libraries}/libopenwave-contacts/Contacts.h" "${libraries}/libopenwave-contacts/ContactsModel.h" DESTINATION include/OpenWave)
openwave_client(FileChooser openwave-filechooser
    "${libraries}/libopenwave-filechooser/OpenWavePortals.cpp" "${libraries}/libopenwave-filechooser/OpenWavePortals.h")
openwave_bus(openwave-filechooser)
target_link_libraries(openwave-filechooser PRIVATE openwave-identity)
target_include_directories(openwave-filechooser PRIVATE "${CMAKE_SYSROOT}/usr/include/gio-unix-2.0")
openwave_client(Applications openwave-applications
    "${libraries}/libopenwave-applications/ApplicationChannel.cpp" "${libraries}/libopenwave-applications/ApplicationChannel.h"
    "${libraries}/libopenwave-applications/ApplicationsClient.cpp" "${libraries}/libopenwave-applications/ApplicationsClient.h"
    "${libraries}/libopenwave-applications/BackgroundRefresh.cpp" "${libraries}/libopenwave-applications/BackgroundRefresh.h")
openwave_bus(openwave-applications)
target_link_libraries(openwave-applications PRIVATE openwave-identity)
target_link_libraries(openwave-applications PUBLIC Qt6::Network)
find_package(Qt6 6.10 REQUIRED COMPONENTS GuiPrivate WaylandClient)
openwave_client(Cover openwave-cover
    "${libraries}/libopenwave-cover/ApplicationCover.cpp" "${libraries}/libopenwave-cover/ApplicationCover.h")
qt6_generate_wayland_protocol_client_sources(openwave-cover
    FILES "${libraries}/libopenwave-cover/openwave-cover-v1.xml")
target_compile_options(openwave-cover PRIVATE -include wayland-client-protocol.h)
target_include_directories(openwave-cover PUBLIC "$<BUILD_INTERFACE:${libraries}/libopenwave-cover>")
target_link_libraries(openwave-cover PUBLIC Qt6::Gui Qt6::Qml PRIVATE Qt6::GuiPrivate Qt6::WaylandClient)
openwave_qml_module(Cover openwave-cover OpenWave/Cover)
install(FILES "${libraries}/libopenwave-cover/ApplicationCover.h" DESTINATION include/OpenWave)
install(FILES "${libraries}/libopenwave-cover/openwave-cover-v1.xml" DESTINATION share/openwave/protocols)

find_package(Qt6 6.10 REQUIRED COMPONENTS WaylandClientPrivate)
openwave_client(Overlay openwave-overlay
    "${libraries}/libopenwave-overlay/Overlay.cpp" "${libraries}/libopenwave-overlay/Overlay.h"
    "${libraries}/libopenwave-overlay/OverlaySurface.cpp" "${libraries}/libopenwave-overlay/OverlaySurface.h")
qt6_generate_wayland_protocol_client_sources(openwave-overlay
    FILES "${libraries}/libopenwave-overlay/wlr-layer-shell-unstable-v1.xml")
target_compile_options(openwave-overlay PRIVATE -include wayland-client-protocol.h)
target_include_directories(openwave-overlay PRIVATE "${libraries}/libopenwave-permissions")
target_include_directories(openwave-overlay PUBLIC "$<BUILD_INTERFACE:${libraries}/libopenwave-overlay>")
target_link_libraries(openwave-overlay PUBLIC Qt6::Qml Qt6::Quick
    PRIVATE Qt6::GuiPrivate Qt6::WaylandClientPrivate openwave-permissions)
openwave_qml_module(Overlay openwave-overlay OpenWave/Overlay)
install(FILES "${libraries}/libopenwave-overlay/Overlay.h" DESTINATION include/OpenWave)

openwave_client(Wallpaper openwave-wallpaper
    "${libraries}/libopenwave-wallpaper/WallpaperClient.cpp" "${libraries}/libopenwave-wallpaper/WallpaperClient.h")
openwave_bus(openwave-wallpaper)
target_link_libraries(openwave-wallpaper PRIVATE openwave-identity)
target_link_libraries(openwave-wallpaper PUBLIC Qt6::Gui)
openwave_client(Time openwave-time
    "${libraries}/libopenwave-time/TimeBackend.cpp" "${libraries}/libopenwave-time/TimeBackend.h")
openwave_bus(openwave-time)
target_link_libraries(openwave-time PRIVATE openwave-identity)
openwave_client(Connectivity openwave-connectivity
    "${libraries}/libopenwave-connectivity/ConnectivityBackend.cpp"
    "${libraries}/libopenwave-connectivity/ConnectivityBackend.h")
openwave_bus(openwave-connectivity)
target_link_libraries(openwave-connectivity PRIVATE openwave-identity)
openwave_client(SystemControls openwave-system-controls
    "${libraries}/libopenwave-system-controls/QuickMenuBackend.cpp"
    "${libraries}/libopenwave-system-controls/QuickMenuBackend.h"
    "${libraries}/libopenwave-system-controls/HalfBacklight.cpp")
openwave_bus(openwave-system-controls)
target_link_libraries(openwave-system-controls PRIVATE openwave-identity)
target_link_libraries(openwave-system-controls PRIVATE openwave-half)
add_library(openwave-application-services INTERFACE)
set_target_properties(openwave-application-services PROPERTIES EXPORT_NAME ApplicationServices)
target_link_libraries(openwave-application-services INTERFACE openwave-applications openwave-permissions openwave-filechooser openwave-prompts)
install(TARGETS openwave-application-services EXPORT OpenWaveSDKTargets)
install(FILES "${libraries}/libopenwave-application-services/ApplicationServices.h" DESTINATION include/OpenWave)
add_library(openwave-application-data INTERFACE)
set_target_properties(openwave-application-data PROPERTIES EXPORT_NAME ApplicationData)
target_link_libraries(openwave-application-data INTERFACE Qt6::Gui)
target_include_directories(openwave-application-data INTERFACE
    "$<INSTALL_INTERFACE:${api_includedir}>" "$<INSTALL_INTERFACE:${api_includedir}/OpenWave>")
install(TARGETS openwave-application-data EXPORT OpenWaveSDKTargets)
install(FILES
    "${libraries}/libopenwave-prompts/OpenWavePromptClient.h" "${libraries}/libopenwave-prompts/PromptTransport.h"
    "${libraries}/libopenwave-prompts/PromptRendererBackend.h" "${libraries}/libopenwave-filechooser/OpenWavePortals.h"
    "${libraries}/libopenwave-applications/ApplicationChannel.h" "${libraries}/libopenwave-applications/ApplicationsClient.h"
    "${libraries}/libopenwave-applications/BackgroundRefresh.h"
    "${libraries}/libopenwave-wallpaper/WallpaperClient.h"
    "${libraries}/libopenwave-time/TimeBackend.h" "${libraries}/libopenwave-application-data/application-data.h" "${libraries}/libopenwave-application-data/preferences.h"
    "${libraries}/libopenwave-connectivity/ConnectivityBackend.h"
    "${libraries}/libopenwave-system-controls/QuickMenuBackend.h"
    "${libraries}/libopenwave-system-controls/HalfBacklight.h"
    DESTINATION include/OpenWave)
install(CODE "
    file(MAKE_DIRECTORY \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/${api_includedir}\")
    file(CREATE_LINK \"../../../../include/OpenWave\"
        \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/${api_includedir}/OpenWave\"
        SYMBOLIC RESULT openwave_header_link_result)
    if(NOT openwave_header_link_result STREQUAL \"0\")
        message(FATAL_ERROR \"Cannot expose target API headers: \${openwave_header_link_result}\")
    endif()
")
install(EXPORT OpenWaveSDKTargets NAMESPACE OpenWave:: DESTINATION "${api_cmakedir}")
configure_package_config_file(cmake/OpenWaveSDKConfig.cmake.in
    "${CMAKE_CURRENT_BINARY_DIR}/OpenWaveSDKConfig.cmake" INSTALL_DESTINATION "${api_configdir}")
write_basic_package_version_file("${CMAKE_CURRENT_BINARY_DIR}/OpenWaveSDKConfigVersion.cmake"
    VERSION ${PROJECT_VERSION} COMPATIBILITY SameMajorVersion)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/OpenWaveSDKConfig.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/OpenWaveSDKConfigVersion.cmake" DESTINATION "${api_configdir}")

install(FILES "${libraries}/libopenwave-application-data/application-id.h" DESTINATION include/OpenWave)
install(FILES "${CMAKE_CURRENT_LIST_DIR}/../../cmake/OpenWaveBundle.cmake" DESTINATION lib/cmake/OpenWaveSDK)
install(PROGRAMS "${CMAKE_CURRENT_LIST_DIR}/../packer/openwave-pack/openwave-pack" DESTINATION bin)
install(PROGRAMS "${CMAKE_CURRENT_LIST_DIR}/../packer/sourcecreator/sourcecreator" DESTINATION bin)
install(PROGRAMS "${CMAKE_CURRENT_LIST_DIR}/../packer/sourcecreator/sourcecreator-ow" DESTINATION bin)
install(FILES "${CMAKE_CURRENT_LIST_DIR}/../packer/packer.sh" DESTINATION share/openwave)
install(DIRECTORY "${CMAKE_CURRENT_LIST_DIR}/../packer/sourcecreator/blueprints/" DESTINATION share/openwave/blueprints FILES_MATCHING PATTERN "*.blueprint")
install(FILES "${CMAKE_CURRENT_LIST_DIR}/../../cmake/bundle-manifest.cpp" "${CMAKE_CURRENT_LIST_DIR}/../../cmake/bundle-manifest.h"
    DESTINATION lib/cmake/OpenWaveSDK)
