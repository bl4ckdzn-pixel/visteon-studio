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
918f35694afcd988ea09a75034901fe45469d530efed16859a83915ac4eaefb8  ui23.arm
8f331cff08aa307a591b2f820bbc21f687aae52182d068241d329e3a7fce2f63  qt-bench.arm
58cc04fe0eda576eb666a8417240d2f71f8334b45a026f17eac773a762d50294  assembly.json
HASHES
)
