#!/bin/sh
# Ship only the two ARM programs, never either firmware TAR or the guest filesystem.
set -eu
contents=$1
archive=emulator/variants/5532-ARM23-pq28-QEMU-APENAS.tar
target="$contents/Resources/ARM23"
mkdir -p "$target"
for client in jetta23-vmf arm23-display; do
    if [ -n "${VS_ARM23_MODULES:-}" ]; then
        cp "$VS_ARM23_MODULES/$client" "$target/$client"
    elif [ -f "$archive" ]; then
        /usr/bin/tar -xOf "$archive" "opt/vstudio/$client" > "$target/$client"
    else
        rm -f "$target/jetta23-vmf" "$target/arm23-display"
        rmdir "$target"
        echo "Sem módulos ARM23. Defina VS_ARM23_MODULES para habilitar a geração de TARs." >&2
        exit 0
    fi
    chmod 644 "$target/$client"
done
(cd "$target" && shasum -a 256 -c - <<'HASHES'
4cd06c5791a2b32ab226df6d35f0f6dcf6335c3172dbcc83fd7058d232487d1e  jetta23-vmf
e58012f101bbb5666d6eb0e30610f4067c086c873e822c0e4d45c244720bf025  arm23-display
HASHES
)
