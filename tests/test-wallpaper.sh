#!/bin/bash
# test-wallpaper.sh: the wallpaper behind the applications, with a service that sometimes doesn't answer
source "$(dirname "$0")/../../../scripts/tests/checks.sh"
source "$root/scripts/tests/target.sh"
source "$root/scripts/tests/bus.sh"
client=$root/userspace/sdk/libopenwave-wallpaper/WallpaperClient
trap 'stop_bus; rm -rf "$work"' EXIT
moc=$sdk/bin/moc
[[ -x $moc ]] || moc=$(ls "$root"/out/openwave-*/openwave-host/linux-"$(uname -m)"/qt/libexec/moc | head -n 1)
"$moc" "$client.h" -o moc.cpp
qt=(-I "$root/userspace/sdk/libopenwave-identity")
for module in Core Gui; do qt+=(-isystem "$sysroot/usr/include/Qt$module" "-lQt6$module"); done
compile wallpaper "gio-2.0 gio-unix-2.0" -std=c++20 -Wall -Wextra -include "$client.h" "$root/userspace/sdk/tests/wallpaper.cpp" "$client.cpp" \
    moc.cpp "${qt[@]}"
start_bus
export DBUS_SYSTEM_BUS_ADDRESS=$bus_address LC_ALL=C.UTF-8
check "the wallpaper" timeout 30 ./wallpaper
finish
