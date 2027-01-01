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
a251734555e7922dc5de7bb236217a98b44faa44992ee604006b06ca2136b1aa  ui23.arm
8f331cff08aa307a591b2f820bbc21f687aae52182d068241d329e3a7fce2f63  qt-bench.arm
9ffb496c9be145784b8d50e4766c4e2c214f55eedd19c139baefd8cf242e8940  assembly.json
HASHES
)
