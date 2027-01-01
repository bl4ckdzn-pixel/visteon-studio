# Rehearsal in the factory 5532 kernel (QEMU, RAM only). It never touches a radio.
# The packages come without the untouched opt/gresfiles, usr, etc and similar members, which do not fit in RAM here.
A=std_plus_pss-6.5inch_5548_VW_PQ_ROW_UI23.tar
Z=std_plus_pss-6.5inch_5548_VW_PQ_ROW_UI23_REMOVER.tar
T=/t; H=44ccad4211fc8f2fb21f2db46a04271155b8d894735427802baee7467630a6f2
b=/busybox-t; chmod 755 $b
mkdir -p $T; mount -t tmpfs -o size=230m t $T
ok() { if [ "$2" = "$3" ]; then echo "OK $1"; else echo "FALHA $1: '$2' != '$3'"; fi; }
sum() { x=$($b sha256sum $1); echo ${x%% *}; }
unpack() { rm -rf $T/sysupdate/system; mkdir -p $T/sysupdate/system $T/sysupdate/mntPoint; rm -f $T/sysupdate/mntPoint/*; ln -s /pk/$1 $T/sysupdate/mntPoint/$1
  tar -xvf /pk/$1 script -C $T/sysupdate/system > /dev/null; chmod 755 $T/sysupdate/system/script/busybox; }
run() { UI23_ROOT=$T UI23_MARGIN=${1:-24576} $T/sysupdate/system/script/busybox sh $T/sysupdate/system/script/instalar.sh; }
mkdir -p $T/opt $T/pss2; cp /opt/hmi $T/opt/hmi; cp /opt/stdplus.ini $T/opt/

unpack $A
run 999999 > /tmp/o; ok "pouco espaco recusa" $? 1; ok "pouco espaco nao altera" $(sum $T/opt/hmi) $H; [ -d $T/opt/ui23 ] && echo FALHA sobra
echo x >> $T/opt/hmi; run > /tmp/o; ok "hmi desconhecido recusa" $? 1; cp /opt/hmi $T/opt/hmi
sed -i 's/^LIST_SHA=./LIST_SHA=x/' $T/sysupdate/system/script/pacote.conf; run > /tmp/o; ok "lista danificada recusa" $? 1; ok "danificada nao altera" $(sum $T/opt/hmi) $H
unpack $A; run; ok instala $? 0
ok "original guardada" $(sum $T/opt/ui23/original/hmi) $H; ok "marca" "$(grep -c '^AP_VER=7.5.0.4' $T/opt/stdplus.ini)" 1
ok "numero na instalacao" "$(grep -c "^CUSTM_[PM]QB*=5548" $T/opt/stdplus.ini)" 2; ok "seletor" "$(head -1 $T/opt/hmi)" "#!/bin/sh"; ls -l $T/opt/ui23
run > /tmp/o; ok "reinstala" $? 0; ok "original apos reinstalar" $(sum $T/opt/ui23/original/hmi) $H

# The updater's own order over an earlier UI23: script before, factory files, script after.
rm -rf /sysupdate; ln -s $T/sysupdate /sysupdate; export UI23_ROOT=$T; echo dado > $T/opt/ui23/original/velho
unpack $A; cp $T/sysupdate/system/script/after_app_update.fabrica.sh /tmp/fab; echo 'touch /tmp/fabrica-rodou' >> $T/sysupdate/system/script/after_app_update.fabrica.sh
sh /sysupdate/system/script/before_app_update.sh; ok "antes: hmi de fabrica no lugar" $(sum $T/opt/hmi) $H; ok "antes: espaco liberado" "$(ls -d $T/opt/ui23 2>/dev/null)" ""
$b tar -xf /pk/$A -C $T opt; ok "arquivos de fabrica copiados" "$(grep -c '^AP_VER=0.5.0.3' $T/opt/stdplus.ini)" 1
sh /sysupdate/system/script/after_app_update.sh; ok "completo: seletor" "$(head -1 $T/opt/hmi)" "#!/bin/sh"; ok "completo: original" $(sum $T/opt/ui23/original/hmi) $H
ok "numero proprio" "$(grep -c "^CUSTM_[PM]QB*=5548" $T/opt/stdplus.ini)" 2; ok "completo: marca" "$(grep -c '^AP_VER=7.5.0.4' $T/opt/stdplus.ini)" 1; ok "completo: atalho" "$(ls $T/opt/ui23/teclas23)" "$T/opt/ui23/teclas23"; ok "mesma versao guarda os dados" "$(ls /tmp/fabrica-rodou 2>/dev/null)" ""
unpack $A; sed -i 's/^CUSTM_PQ=5548/CUSTM_PQ=5516/' $T/opt/stdplus.ini; echo 'touch /tmp/fabrica-rodou' >> $T/sysupdate/system/script/after_app_update.fabrica.sh
sh /sysupdate/system/script/before_app_update.sh > /tmp/o; $b tar -xf /pk/$A -C $T opt; sh /sysupdate/system/script/after_app_update.sh > /tmp/o; ok "outra versao roda a etapa de fabrica" "$(ls /tmp/fabrica-rodou)" /tmp/fabrica-rodou
ok "outra versao: instalada" $(sum $T/opt/ui23/original/hmi) $H

unpack $Z; run; ok remove $? 0; ok "numero de fabrica de volta" "$(grep -c "^CUSTM_[PM]QB*=5532" $T/opt/stdplus.ini)" 2; ok "hmi de fabrica de volta" $(sum $T/opt/hmi) $H; ok "pasta removida" "$(ls -d $T/opt/ui23 2>/dev/null)" ""
