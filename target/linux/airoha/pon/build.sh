#!/bin/bash
set -euo pipefail
base=$(cd "$(dirname "$0")" && pwd)
out=$1/pon
obj=$2/drivers/net/pon/airoha
feed=/workdir/firmware-wifi-offload-fixes-8617390b64
for host in "$feed"/staging_dir/target-*/host/bin; do
    PATH="$PATH:$host"
done
export RUSTC=${RUSTC:-rustc}
if [[ -z ${CARGO_HOME:-} && -d $feed/dl/cargo/registry ]]; then
    export CARGO_HOME="$feed/dl/cargo"
fi
export CARGO_TARGET_DIR="$1/pon-cargo"
target=aarch64-unknown-linux-musl
mkdir -p "$out"/{bin,modules,firmware/airoha/en7572}
for pkg in airoha-ponctl airoha-pon-daemons; do
    "${CARGO:-cargo}" build --locked --offline --release --target "$target" \
        --manifest-path "$base/src/$pkg/Cargo.toml"
done
install -m755 "$CARGO_TARGET_DIR/$target/release/"{ponctl,airoha-pond} "$out/bin/"
cc="${CROSS_COMPILE:-}gcc"
if [[ -z ${CROSS_COMPILE:-} ]] && command -v musl-gcc >/dev/null; then
    cc=musl-gcc
fi
"$cc" -Os -static -s -o "$out/bin/pon-link" "$base/src/link.c"
for mod in airoha-pon-frontend-core airoha-paged-bosa airoha-en7572 airoha-xpon; do
    "${CROSS_COMPILE:-}strip" --strip-debug -o "$out/modules/$mod.ko" "$obj/$mod.ko"
done
fw=${PON_FIRMWARE_DIR:-$base/../../../../../pon-drivers/airoha-pon-frontends/firmware}
install -m644 "$fw"/A60993.elf.{dm,pm} "$out/firmware/"
for ext in dm pm; do
    ln -sf "../../A60993.elf.$ext" "$out/firmware/airoha/en7572/A60993.elf.$ext"
done
install -m755 "$base"/{start,apply}.sh "$out/"
install -m644 "$base/pon.conf.default" "$out/"
