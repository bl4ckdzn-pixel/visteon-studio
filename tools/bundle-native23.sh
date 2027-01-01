#!/bin/sh
# Integrated bench HMI, Qt substitute and a pinned resource list. Do not package the reference firmware, OEM HMI or its updater.
set -eu
target="$1/Resources/Native23"
src=${VS_NATIVE23_MODULES:-.build/Native23}
rm -f "$target/libui23.so" "$target/libui23page.so" "$target/libui23host.a"
if [ ! -f "$src/assembly.json" ]; then
    if [ -n "${VS_NATIVE23_MODULES:-}" ]; then
        echo "Pasta de componentes ARM ausente." >&2
        exit 1
    fi
    rm -f "$target/assembly.json" "$target/ui23.arm" "$target/qt-bench.arm"
    if [ -d "$target" ]; then rmdir "$target"; fi
    echo "Análise da central disponível sem exportação dos módulos ARM." >&2
    exit 0
fi
mkdir -p "$target"
for lib in ui23.arm qt-bench.arm assembly.json; do
    cp "$src/$lib" "$target/$lib"
    chmod 644 "$target/$lib"
done
(cd "$target" && shasum -a 256 -c - <<'HASHES'
b8aa6f5528d884a5ba5c3ee9cd3c1bd1925ffda53574d9fe7064ccbc30994a5a  ui23.arm
8f331cff08aa307a591b2f820bbc21f687aae52182d068241d329e3a7fce2f63  qt-bench.arm
51e058bd971cd98ac98a472276d71f0779cdf0f0f8f861e82924b895faf6ebc3  assembly.json
HASHES
)
