#!/bin/sh
# Run by the factory updater from /sysupdate/system/script.
s=/sysupdate/system/script
chmod 755 $s/busybox
# The factory step clears data kept by an older release. The same release keeps the owner's data.
[ -e $s/mesma-versao ] || /bin/sh $s/after_app_update.fabrica.sh
$s/busybox sh $s/instalar.sh
exit 0
