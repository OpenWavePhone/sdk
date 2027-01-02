#!/bin/bash
# test-contacts.sh PROGRAM: the library against the real contacts service, on a private bus and with a database in a folder of the
# tests. PROGRAM is contacts-test, which CMakeLists.txt builds with the SDK.
test_program=$(realpath "$1") test_folder=$(dirname "$(realpath "$0")")
source "$test_folder/../../../../scripts/tests/checks.sh"
source "$root/scripts/tests/target.sh"
source "$root/scripts/tests/bus.sh"
here=$root/userspace/daemons/contactsd used="gio-2.0 gio-unix-2.0 libxml-2.0 libselinux" qt=(-isystem "$sysroot/usr/include/qtcontacts-sqlite-qt6-extensions")
for module in Core Contacts Versit; do qt+=(-isystem "$sysroot/usr/include/Qt$module" "-lQt6$module"); done
compile client "gio-2.0 gio-unix-2.0" "$here/tests/client.c" & jobs=($!)
for file in "$here"/{main,store,card,number}.cpp; do
    compile "$(basename "$file" .cpp).o" "$used" -c -std=c++20 -Wno-unused-command-line-argument -fPIC -DQT_NO_KEYWORDS \
        -DCONTACTS_TESTING "$file" "${qt[@]}" & jobs+=($!)
done
compile Identity.o "$used" -c -Wno-unused-command-line-argument "$identity" & jobs+=($!)
compile Xml.o "$used" -c -Wno-unused-command-line-argument "$xml" & jobs+=($!)
for job in "${jobs[@]}"; do wait $job; done
compile contactsd "$used" {main,store,card,number,Identity,Xml}.o "${qt[@]}" -lc++ -lc++abi -lunwind

answers= daemon=
trap 'stop_program $daemon $answers; stop_bus; rm -rf "$work"' EXIT
export CONTACTS_FOLDER=$work/contacts QT_PLUGIN_PATH=$sysroot/usr/plugins LC_ALL=C.UTF-8
export QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software QML_IMPORT_PATH=$sysroot/usr/qml
unset DBUS_SESSION_BUS_ADDRESS
start_bus
start_client
connect watcher > /dev/null
export DBUS_SYSTEM_BUS_ADDRESS=$bus_address
./client serve &
answers=$!
until_true owned watcher org.openwave.Applications || exit 1
# Like systemd, this starts the service again when it has ended.
keep_running()
{
    trap 'kill $(cat daemon.pid); exit' TERM
    while :; do
        LD_LIBRARY_PATH=$libraries ./contactsd >> daemon.log 2>&1 &
        echo $! > daemon.pid
        wait $! || true
        sleep 1
    done
}
keep_running &
daemon=$!
until_true owned watcher org.openwave.Contacts || { cat daemon.log; exit 1; }
timeout 60 "$test_program" $TESTS
check "the service is still there" kill -0 $(cat daemon.pid)
check "nothing to complain about" not grep -qE 'CRITICAL|WARNING|assertion' daemon.log
finish
