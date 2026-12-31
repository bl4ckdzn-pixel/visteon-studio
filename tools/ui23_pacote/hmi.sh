#!/bin/sh
# Takes the place of /opt/hmi. Any doubt ends in the factory screen program.
[ -x /opt/ui23/busybox ] && [ -r /opt/ui23/seletor.sh ] && exec /opt/ui23/busybox sh /opt/ui23/seletor.sh "$@"
exec /opt/ui23/original/hmi "$@"
