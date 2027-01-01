# Installs or removes UI23, after the updater has copied its files. Nothing outside /opt/ui23, /opt/hmi, /pss2/ui23 and the version mark is written.
R=${UI23_ROOT:-}
S=$R/sysupdate/system/script
M=$R/sysupdate/mntPoint
D=$R/opt/ui23
P=$R/pss2/ui23
B=$S/busybox
MARGIN=${UI23_MARGIN:-24576}
. "$S/pacote.conf"
note=
say() { echo "UI23: $*"; note="$note$*
"; }
sum() { x=$("$B" sha256sum "$1" 2>/dev/null) && echo "${x%% *}"; }
finish() {
    "$B" sync
    for d in "$M" "$M"/*; do [ -f "$d/$PACKAGE" ] && echo "$note" > "$d/ui23-resultado.txt" 2>/dev/null; done
    "$B" sync
    exit "$1"
}
fail() { say "NAO instalada: $*. A interface de fabrica nao foi alterada."; "$B" rm -rf "$D.new"; finish 1; }

if [ "$(sum "$R/opt/hmi")" = "$HMI_SHA" ]; then now=$R/opt/hmi
elif [ "$(sum "$D/original/hmi")" = "$HMI_SHA" ]; then now=$D/original/hmi
else fail "o /opt/hmi desta central nao e o da 5532 LS"; fi
say "interface de fabrica conferida"

# Software number of the system information screen: the one of this package, or the factory one after the removal.
number() {
    f=$R/opt/stdplus.ini
    "$B" sed "s/^\(CUSTM_[PM]QB*=\)55[0-9][0-9]/\1$1/" "$f" > "$f.ui23" && [ -s "$f.ui23" ] && "$B" mv "$f.ui23" "$f" &&
        say "numero de software: $1"
}

# The updater refuses a package with the installed version. Without another mark it would refuse the plain 5532.
mark() {
    f=$R/opt/stdplus.ini
    "$B" grep -q '^AP_VER=[07]\.5\.0\.3' "$f" || { say "marca de versao ja diferente ou desconhecida: mantida"; return; }
    "$B" sed 's/^AP_VER=[07]\.5\.0\.3/AP_VER=7.5.0.4/' "$f" > "$f.ui23" && [ -s "$f.ui23" ] && "$B" mv "$f.ui23" "$f" &&
        say "marca de versao 7.5.0.4: a 5532 original sera aceita depois"
}

if [ "$MODE" = remover ]; then
    if [ "$now" != "$R/opt/hmi" ]; then
        "$B" cp "$now" "$R/opt/hmi.ui23" && "$B" chmod 755 "$R/opt/hmi.ui23" && "$B" sync &&
            [ "$(sum "$R/opt/hmi.ui23")" = "$HMI_SHA" ] || { "$B" rm -f "$R/opt/hmi.ui23"; fail "copia da interface de fabrica falhou"; }
        "$B" mv "$R/opt/hmi.ui23" "$R/opt/hmi" || fail "troca do /opt/hmi falhou"
        "$B" sync
    fi
    "$B" rm -rf "$D" "$P"
    mark
    number 5532
    say "UI23 removida"
    finish 0
fi

pkg=
for f in "$M/$PACKAGE" "$M"/*/"$PACKAGE"; do [ -f "$f" ] && pkg=$f && break; done
[ -n "$pkg" ] || fail "pacote nao encontrado no pendrive"
free=$("$B" df -P -k "$R/opt" | "$B" awk 'NR==2{print $4}')
case "$free" in ''|*[!0-9]*) fail "espaco livre desconhecido" ;; esac
say "espaco livre: $free KiB; necessario: $((NEED_KB + MARGIN)) KiB"
[ "$free" -ge $((NEED_KB + MARGIN)) ] || fail "pouco espaco livre"
"$B" rm -rf "$D.new"
"$B" mkdir -p "$D.new/original" || fail "pasta nao criada"
"$B" tar -xf "$pkg" -C "$D.new" ui23 || fail "extracao falhou"
[ "$(sum "$D.new/ui23/SHA256SUMS")" = "$LIST_SHA" ] || fail "lista de arquivos danificada"
(cd "$D.new/ui23" && "$B" sha256sum -c SHA256SUMS > /dev/null 2>&1) || fail "arquivo danificado"
"$B" mv "$D.new"/ui23/* "$D.new/" && "$B" rmdir "$D.new/ui23" || fail "organizacao dos arquivos falhou"
"$B" chmod 755 "$D.new/busybox" "$D.new/hmi" "$D.new/hmi.sh" "$D.new/teclas23" "$D.new/tela23/tela23"
"$B" cp "$now" "$D.new/original/hmi" && "$B" chmod 755 "$D.new/original/hmi" && "$B" sync
[ "$(sum "$D.new/original/hmi")" = "$HMI_SHA" ] || fail "copia da interface de fabrica falhou"

# On a second install /opt/hmi already points into $D, so the old folder leaves only after the new one is complete.
"$B" rm -rf "$D.old"
[ ! -d "$D" ] || "$B" mv "$D" "$D.old" || fail "pasta anterior nao saiu"
"$B" mv "$D.new" "$D" || { "$B" mv "$D.old" "$D"; fail "troca da pasta falhou"; }
"$B" sync
"$B" rm -rf "$P"
"$B" cp "$D/hmi.sh" "$R/opt/hmi.ui23" && "$B" chmod 755 "$R/opt/hmi.ui23" && "$B" sync &&
    "$B" cmp -s "$D/hmi.sh" "$R/opt/hmi.ui23" && "$B" mv "$R/opt/hmi.ui23" "$R/opt/hmi" || { "$B" rm -f "$R/opt/hmi.ui23"; fail "seletor nao instalado"; }
"$B" sync
"$B" rm -rf "$D.old"
mark
number "$VERSION"
say "UI23 instalada"
finish 0
