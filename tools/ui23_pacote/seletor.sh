# Runs UI23 or the factory screen program and changes between them.
#
# SETUP and both dials held for 15 seconds change to the other one, now and in the next starts (see teclas23.c).
# A UI23 that stops by itself is opened again. The factory program opens only after 4 stops in 10 minutes, or after
# 5 starts in a row that lasted under 30 seconds, and only until the next start.
# The direct path to the graphics chip (UI23_GPU) is left out after a crash in the first 30 seconds, and in a start
# that follows a short one. The pictures are the same, only slower.
# A file named ui23-desligar or ui23-ligar on a USB stick or SD card does the same as the keys.
D=${UI23_DIR:-/opt/ui23}
P=${UI23_STATE:-/pss2/ui23}
MOUNTS=${UI23_MOUNTS:-/proc/mounts}
KEYS=${UI23_KEYS:-/dev/event0}
HOLD=${UI23_HOLD:-15}
GOOD=${UI23_GOOD:-30}
WINDOW=${UI23_WINDOW:-600}
B=$D/busybox
factory() { exec "$D/original/hmi" "$@"; }
save() { echo "$2" > "$P/$1.new" && "$B" mv "$P/$1.new" "$P/$1"; "$B" sync; }
clock() { "$B" cut -d. -f1 /proc/uptime; }
swap() {
    if [ -e "$P/desligada" ]; then "$B" rm -f "$P/desligada"; "$B" sync; else save desligada "$1"; fi
    "$B" rm -f "$P/atalho" "$P/trocar" "$P/tentativas"
    "$B" sync
}
stopped() {
    echo "codigo $1 aos $(clock) s ($2)" >> "$P/quedas.txt" 2>/dev/null
    "$B" tail -n 30 "$P/quedas.txt" > "$P/quedas.new" 2>/dev/null && "$B" mv "$P/quedas.new" "$P/quedas.txt"
}

"$B" mkdir -p "$P" 2>/dev/null
[ -x "$D/hmi" ] || factory "$@"
# Without a place to write, neither the keys nor the count below could take effect.
save teste 1 2>/dev/null
[ "$("$B" cat "$P/teste" 2>/dev/null)" = 1 ] || factory "$@"
"$B" rm -f "$P/teste"
# The radio restarted while the keys were still held: complete the change.
[ -e "$P/atalho" ] || [ -e "$P/trocar" ] && swap "botoes, com reinicio"

once=
if [ ! -e "$P/desligada" ]; then
    n=$("$B" cat "$P/tentativas" 2>/dev/null)
    case "$n" in [0-4]) ;; 5) once=1 ;; *) n=0 ;; esac
    [ "$n" = 0 ] || export UI23_GPU=0
    if [ -n "$once" ]; then "$B" rm -f "$P/tentativas"; stopped "-" "5 partidas curtas"; else save tentativas $((n + 1)); fi
fi

t1= t2= t3=
while :; do
    recv=
    if [ -e "$P/desligada" ] || [ -n "$once" ]; then
        new=
        "$D/original/hmi" "$@" &
        ui=$!
    else
        new=1
        [ -e "$P/envio-comum" ] && export UI23_GPU=0
        if [ -x "$D/tela23/tela23" ]; then
            T23_LIB=$D/tela23 T23_BOX=$B T23_DATA=$P/tela23 "$B" sh "$D/tela23/tela23.sh" > /dev/null 2>&1 &
            recv=$!
        fi
        "$D/hmi" "$@" &
        ui=$!
    fi
    began=$(clock)
    "$D/teclas23" "$KEYS" "$P" "$HOLD" $ui > /dev/null 2>&1 &
    keys=$!
    (
        t=0
        while "$B" kill -0 $ui 2>/dev/null; do
            "$B" sleep 5
            t=$((t + 5))
            [ $t -ge "$GOOD" ] && [ -e "$P/tentativas" ] && "$B" kill -0 $ui 2>/dev/null && "$B" rm -f "$P/tentativas"
            while read -r dev dir type rest; do
                case "$type" in vfat|msdos|exfat|fuseblk) ;; *) continue ;; esac
                f=ui23-ligar
                [ -e "$P/desligada" ] || f=ui23-desligar
                [ -e "$dir/$f" ] || continue
                : > "$P/trocar"
                "$B" kill $ui 2>/dev/null
                "$B" sleep 2
                "$B" kill -9 $ui 2>/dev/null
                exit 0
            done < "$MOUNTS"
        done
    ) &
    watch=$!
    wait $ui
    code=$?
    "$B" kill $keys $watch $recv 2>/dev/null
    wait $keys $watch 2>/dev/null
    if [ -e "$P/trocar" ]; then
        swap "botoes ou arquivo"
        once= t1= t2= t3=
        continue
    fi
    # Same as without this selector.
    [ -n "$new" ] || exit $code
    stopped $code "UI23"
    now=$(clock)
    case $code in 132|134|135|136|139)
        [ $((now - began)) -lt "$GOOD" ] && save envio-comum "codigo $code" ;;
    esac
    [ -n "$t1" ] && [ $((now - t1)) -lt "$WINDOW" ] && once=1
    t1=$t2 t2=$t3 t3=$now
    "$B" sleep 1
done
