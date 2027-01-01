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
ff22bf2686610981e7a09d6bc3dadbdb47dcdde22232965781c0623d0ee418c9  ui23.arm
8f331cff08aa307a591b2f820bbc21f687aae52182d068241d329e3a7fce2f63  qt-bench.arm
43efc65f4bf9f9fa97cd70f7352ce2a49252850a9d9085d8bf424fa90a7ebf03  assembly.json
HASHES
)
