#!/bin/sh
# Offline. Fakes the network card, the tools and librespot. No account, no sound.
set -eu
here=$(cd "$(dirname "$0")" && pwd)
t=$(mktemp -d)
trap 'rm -rf "$t"' EXIT
export S23_RUN="$t/run" S23_DATA="$t/data" S23_NET="$t/net" S23_LIB="$t/lib" S23_ONCE=1 S23_BOX= PATH="$t/bin:$PATH"
mkdir -p "$t/bin" "$t/lib" "$t/net"
is() { [ "$(cat "$t/run/status")" = "$1" ] || { echo "expected $1, got $(cat "$t/run/status")"; exit 1; }; }
fake() { printf '#!/bin/sh\n%s\n' "$2" > "$1"; chmod +x "$1"; }
fake "$t/bin/sleep" 'exit 0'
fake "$t/bin/ifconfig" 'exit 0'
fake "$t/bin/udhcpc" "echo \"\$@\" > $t/dhcp; exit \${NO_LEASE:-0}"
fake "$t/bin/date" 'echo ${YEAR:-2027}'
fake "$t/lib/librespot" "cp $t/run/status $t/seen; echo \"\$@\" > $t/args; [ -p \"\$LIBRESPOT_CONTROL\" ]"
go() { sh "$here/spotify23.sh"; }
go; is no-bridge
# Another USB network card is not ours.
mkdir -p "$t/usb/9-1/9-1:1.0" "$t/net/eth0"
echo 0b95 > "$t/usb/9-1/idVendor"; echo 772a > "$t/usb/9-1/idProduct"
ln -s "$t/usb/9-1/9-1:1.0" "$t/net/eth0/device"
go; is no-bridge
echo 1209 > "$t/usb/9-1/idVendor"; echo 0001 > "$t/usb/9-1/idProduct"
(export NO_LEASE=1; go); is no-network
(export YEAR=2014; go); is no-date
[ ! -e "$t/args" ]
go; is restarting
[ "$(cat "$t/seen")" = waiting ]
grep -q -- '-i eth0' "$t/dhcp"
grep -q 'plughw:0,2' "$t/args"
(export PLAYER_EVENT=track_changed NAME='Faixa de teste' ARTISTS='Um
Dois'; go)
[ "$(sed -n 1p "$t/run/track")" = 'Faixa de teste ' ] && [ "$(sed -n 2p "$t/run/track")" = 'Um Dois ' ]
(export PLAYER_EVENT=playing; go); is playing
(export PLAYER_EVENT=paused; go); is paused
(export PLAYER_EVENT=volume_changed; go); is paused
(export PLAYER_EVENT=stopped; go); is waiting
echo 'Spotify launcher states, card check and events OK (fakes)'
