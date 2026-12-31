#!/bin/sh
# Offline. Fakes the network card, the tools and the receiver.
set -eu
here=$(cd "$(dirname "$0")" && pwd)
t=$(mktemp -d)
trap 'rm -rf "$t"' EXIT
export T23_RUN="$t/run" T23_DATA="$t/data" T23_NET="$t/net" T23_LIB="$t/lib" T23_ONCE=1 T23_BOX= PATH="$t/bin:$PATH"
mkdir -p "$t/bin" "$t/lib" "$t/net/usb0" "$t/usb/9-1/9-1:1.0"
is() { [ "$(cat "$t/run/status")" = "$1" ] || { echo "expected $1, got $(cat "$t/run/status")"; exit 1; }; }
fake() { printf '#!/bin/sh\n%s\n' "$2" > "$1"; chmod +x "$1"; }
fake "$t/bin/sleep" 'exec /bin/sleep 0.1'
fake "$t/bin/ifconfig" "echo \"\$@\" > $t/if"
fake "$t/bin/udhcpd" "cp \"\$2\" $t/dhcp; exec /bin/sleep 5"
fake "$t/lib/tela23" "echo \"\$@\" > $t/args; [ -p \"\$T23_RUN/cmd\" ]; exec /bin/sleep 0.3"
echo 02:00:00:00:00:01 > "$t/net/usb0/address"
echo 1209 > "$t/usb/9-1/idVendor"; echo 0001 > "$t/usb/9-1/idProduct"; echo 0100 > "$t/usb/9-1/bcdDevice"
ln -s "$t/usb/9-1/9-1:1.0" "$t/net/usb0/device"
sh "$here/tela23.sh"; is no-bridge
[ ! -e "$t/if" ]                                   # the phone's network is not touched
echo 0200 > "$t/usb/9-1/bcdDevice"
sh "$here/tela23.sh"; is restarting
grep -q '^usb0 192.168.23.1 ' "$t/if"
grep -q '^interface usb0' "$t/dhcp"
! grep -qiE 'router|dns' "$t/dhcp"                 # the phone keeps its mobile data
grep -q -- '--mac 02:00:00:00:00:01' "$t/args"
echo 'Mirroring launcher, card check and addresses OK (fakes)'
