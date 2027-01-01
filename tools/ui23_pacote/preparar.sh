# Puts the factory screen program back and frees the space of an earlier UI23, so the updater has room for its files.
R=${UI23_ROOT:-}
S=$R/sysupdate/system/script
D=$R/opt/ui23
B=$S/busybox
. "$S/pacote.conf"
sum() { x=$("$B" sha256sum "$1" 2>/dev/null) && echo "${x%% *}"; }
"$B" grep -q '^CUSTM_PQ=55\(32\|47\|48\)' "$R/opt/stdplus.ini" && : > "$S/mesma-versao"
if [ "$(sum "$D/original/hmi")" = "$HMI_SHA" ]; then
    # A rename needs no space and cannot stop halfway.
    "$B" mv "$D/original/hmi" "$R/opt/hmi" && "$B" sync
fi
if [ "$(sum "$R/opt/hmi")" = "$HMI_SHA" ]; then
    "$B" rm -rf "$D" "$D.new" "$D.old"
    echo "UI23: espaco da versao anterior liberado"
else
    echo "UI23: interface de fabrica nao encontrada; nada foi apagado"
fi
"$B" sync
exit 0
