#!/bin/sh
# Run by the factory updater before it copies the new files.
s=/sysupdate/system/script
chmod 755 $s/busybox
$s/busybox sh $s/preparar.sh
exit 0
