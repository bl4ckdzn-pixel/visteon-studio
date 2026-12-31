#!/bin/sh
# Builds librespot for the radio on Linux x86-64 (used on Colab). Needs rustup
# 1.85.1 with armv7-unknown-linux-musleabihf, zig 0.13.0 and cargo-zigbuild.
set -eu
here=$(cd "$(dirname "$0")" && pwd)
out=${1:-librespot23}
work=$(mktemp -d)
git clone -q --depth 1 -b v0.8.0 https://github.com/librespot-org/librespot "$work/librespot"
python3 "$here/control.py" "$work/librespot/src/main.rs"
# Kernel 3.0 has no SO_REUSEPORT (3.9). SO_REUSEADDR, already set, is enough
# there to share the multicast port with the radio's own name service.
(cd "$work/librespot" && cargo fetch --locked && cargo clean -p libmdns 2>/dev/null || true)
python3 "$here/reuseport.py" "${CARGO_HOME:-$HOME/.cargo}"
(cd "$work/librespot" && CARGO_PROFILE_RELEASE_STRIP=symbols CARGO_PROFILE_RELEASE_LTO=thin \
    cargo zigbuild --locked --release --target armv7-unknown-linux-musleabihf \
    --no-default-features --features rustls-tls-webpki-roots,with-libmdns)
cp "$work/librespot/target/armv7-unknown-linux-musleabihf/release/librespot" "$out"
