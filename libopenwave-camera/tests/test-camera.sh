#!/bin/bash
# test-camera.sh PROGRAM: the library against the real camera service, on a private bus and with the camera of the service's own
# tests. PROGRAM is camera-test, which CMakeLists.txt builds with the SDK.
test_program=$(realpath "$1") test_folder=$(dirname "$(realpath "$0")")
source "$test_folder/../../../../scripts/tests/checks.sh"
source "$root/scripts/tests/target.sh"
source "$root/scripts/tests/bus.sh"
service_tests=$root/userspace/daemons/camerad/tests used="gio-2.0 gio-unix-2.0 libxml-2.0 libselinux libjpeg"
compile answers "$used" "$service_tests/client.c" -lm &
compile camerad "$used" -DCAMERA_TESTING "$service_tests/device.c" "$service_tests"/../{main,choose,picture,album}.c "$identity" "$xml" -lm
wait $!
answers= daemon=
trap 'stop_program $daemon $answers; stop_bus; rm -rf "$work"' EXIT
export CAMERA_HOME=$work/home QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software
mkdir "$CAMERA_HOME"
start_bus
start_client
connect watcher > /dev/null
export DBUS_SYSTEM_BUS_ADDRESS=$bus_address
./answers serve &
answers=$!
./camerad > daemon.log 2>&1 &
daemon=$!
until_true owned watcher org.openwave.Permissions && until_true owned watcher org.openwave.Camera || { cat daemon.log; exit 1; }
timeout 60 "$test_program"
check "the service is still there" kill -0 $daemon
check "nothing to complain about" not grep -qE 'CRITICAL|assertion' daemon.log
finish
