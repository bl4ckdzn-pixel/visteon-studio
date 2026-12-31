#!/bin/sh
# Gives the phone an address on the bridge's own Wi-Fi and runs the mirroring
# receiver. No router and no name server are offered, so that the phone keeps
# its mobile data for the apps.
# Test hooks: T23_RUN, T23_NET, T23_LIB, T23_DATA, T23_ONCE, T23_BOX.
here=${T23_LIB:-/opt/tela23}
export T23_RUN="${T23_RUN:-/tmp/tela23}"
run=$T23_RUN
data=${T23_DATA:-/var/local/tela23}
net=${T23_NET:-/sys/class/net}
say() { echo "$1" > "$run/status.new" && mv "$run/status.new" "$run/status"; }

box=${T23_BOX-$here/busybox}
if [ -n "$box" ]; then
    "$box" mkdir -p "$run/bin" && "$box" --install -s "$run/bin" || exit 1
    export PATH="$run/bin:$PATH"
fi
mkdir -p "$run" "$data" || exit 1
[ -p "$run/cmd" ] || mkfifo -m 600 "$run/cmd" || exit 1
child= dhcp=
leave() { kill $child $dhcp 2>/dev/null; rm -f "$run/status"; exit 0; }
trap leave INT TERM HUP

# Version 02.00 of the bridge is its access point. As a client of the phone's
# own network (01.00) it belongs to spotify23.sh, and is left alone.
card() {
    for i in "$net"/*; do
        d=$i/device/..
        [ "$(cat "$d/idVendor" 2>/dev/null)$(cat "$d/idProduct" 2>/dev/null)" = 12090001 ] || continue
        [ "$(cat "$d/bcdDevice" 2>/dev/null)" = 0200 ] && { echo "${i##*/}"; return 0; }
    done
    return 1
}

while :; do
    if ! nic=$(card); then say no-bridge
    elif ! ifconfig "$nic" 192.168.23.1 netmask 255.255.255.0 up; then say no-bridge
    else
        : > "$run/leases"
        cat > "$run/dhcp.conf" <<X
start 192.168.23.10
end 192.168.23.20
interface $nic
lease_file $run/leases
pidfile $run/dhcp.pid
option subnet 255.255.255.0
option lease 3600
X
        udhcpd -f "$run/dhcp.conf" > /dev/null 2>&1 &
        dhcp=$!
        LD_LIBRARY_PATH="/opt/lib:$LD_LIBRARY_PATH" "$here/tela23" --name "Jetta UI23" \
            --mac "$(cat "$net/$nic/address")" --key "$data/key.pem" > "$run/log" 2>&1 &
        child=$!
        # The card goes away with the bridge; the receiver does not notice.
        while kill -0 "$child" 2>/dev/null && [ -e "$net/$nic" ]; do sleep 2; done
        kill $child $dhcp 2>/dev/null
        wait "$child"
        child= dhcp=
        say restarting
    fi
    [ -n "$T23_ONCE" ] && break
    sleep 5
done
