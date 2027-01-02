# The library with the real contacts service. test-contacts.sh starts it.
cmake_minimum_required(VERSION 3.21)
project(OpenWaveContactsTest LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
find_package(Qt6 6.10 REQUIRED COMPONENTS Quick Test)
find_package(OpenWaveSDK REQUIRED COMPONENTS Permissions Identity)
qt_standard_project_setup(REQUIRES 6.10)
qt_add_executable(contacts-test tst_contacts.cpp ../Contacts.cpp ../Contacts.h ../ContactsModel.cpp ../ContactsModel.h
    ../ContactsOrder.cpp ../ContactsOrder.h)
target_compile_definitions(contacts-test PRIVATE OPENWAVE_CONTACTS_TESTING)
target_compile_options(contacts-test PRIVATE -Wall -Wextra)
target_include_directories(contacts-test PRIVATE "${CMAKE_SYSROOT}/usr/include/glib-2.0" "${CMAKE_SYSROOT}/usr/lib64/glib-2.0/include"
    "${CMAKE_SYSROOT}/usr/include/gio-unix-2.0" "${CMAKE_CURRENT_SOURCE_DIR}/.." "${CMAKE_CURRENT_SOURCE_DIR}/../../libopenwave-permissions"
    "${CMAKE_CURRENT_SOURCE_DIR}/../../libopenwave-identity")
target_link_libraries(contacts-test PRIVATE Qt6::Quick Qt6::Test OpenWave::Permissions OpenWave::Identity gio-2.0 gobject-2.0 glib-2.0)
