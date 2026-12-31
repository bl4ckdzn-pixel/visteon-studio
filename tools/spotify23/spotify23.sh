#!/bin/sh
# Runs librespot on the radio and tells the UI23 page what it is doing.
# Network: the bridge's USB network card. Sound: the media output, which is
# heard while "Media" is the selected source and no USB stick is playing.
# Test hooks: S23_RUN, S23_NET, S23_LIB, S23_DATA, S23_ONCE.
here=${S23_LIB:-/opt/spotify23}
run=${S23_RUN:-/tmp/spotify23}
data=${S23_DATA:-/var/local/spotify23}
net=${S23_NET:-/sys/class/net}
say() { echo "$1" > "$run/status.new" && mv "$run/status.new" "$run/status"; }

# librespot calls this same file for each player event.
if [ -n "$PLAYER_EVENT" ]; then
    case $PLAYER_EVENT in
    track_changed)
        { echo "$NAME" | tr '\n' ' '; echo; echo "${ARTISTS:-$SHOW_NAME}" | tr '\n' ' '; echo; } > "$run/track.new"
        mv "$run/track.new" "$run/track" ;;
    playing) say playing ;;
    paused) say paused ;;
    stopped|session_connected|session_disconnected) say waiting ;;
    esac
    exit 0
fi

# The update package of 5532 has no DHCP client. Every tool comes from our own
# static busybox, except aplay.
box=${S23_BOX-$here/busybox}
if [ -n "$box" ]; then
    "$box" mkdir -p "$run/bin" && "$box" --install -s "$run/bin" || exit 1
    export PATH="$run/bin:$PATH"
fi
mkdir -p "$run" "$data" || exit 1
[ -p "$run/cmd" ] || mkfifo -m 600 "$run/cmd" || exit 1
child=
leave() { [ -n "$child" ] && kill "$child" 2>/dev/null; rm -f "$run/status" "$run/track"; exit 0; }
trap leave INT TERM HUP

# The bridge is found by its USB identity. Any other network card is left alone.
card() {
    for i in "$net"/*; do
        [ "$(cat "$i/device/../idVendor" 2>/dev/null)$(cat "$i/device/../idProduct" 2>/dev/null)" = 12090001 ] &&
            { echo "${i##*/}"; return 0; }
    done
    return 1
}

while :; do
    rm -f "$run/track"
    if ! nic=$(card); then say no-bridge
    elif ! ifconfig "$nic" up || ! udhcpc -i "$nic" -n -q -t 5 -s "$here/dhcp.sh" >/dev/null 2>&1; then say no-network
    # Certificates are checked against the clock.
    elif [ "$(date +%Y)" -lt 2026 ]; then say no-date
    else
        say waiting
        LIBRESPOT_CONTROL="$run/cmd" "$here/librespot" --name "Jetta UI23" --device-type automobile \
            --backend subprocess --device "aplay -q -D plughw:0,2 -t raw -f S16_LE -r 44100 -c 2" \
            --format S16 --bitrate 160 --initial-volume 100 --volume-ctrl fixed \
            --system-cache "$data" --disable-audio-cache --onevent "$here/spotify23.sh" \
            > "$run/log" 2>&1 &
        child=$!
        wait "$child"
        child=
        say restarting
    fi
    [ -n "$S23_ONCE" ] && break
    sleep 5
done
