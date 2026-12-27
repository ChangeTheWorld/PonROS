#!/bin/bash
set -euo pipefail
here=$(realpath "$(dirname "$0")")
build=${1:?missing build directory}
test -s "$build/obj/Module.symvers"
archive=$2
jobs=$3
src=$build/wifi-backports
out=$build/wifi

echo "2415bc529ca25be0aa597f9638d8b6fc4138080bbaea96881a38101896df6703  $archive" | sha256sum -c -
rm -rf "$src" "$out"
mkdir -p "$src" "$out/modules"
tar -xJf "$archive" --strip-components=1 -C "$src"
for patchfile in "$here"/*.patch; do
    patch -d "$src" -p1 < "$patchfile"
done
cp "$here/defconfig" "$src/defconfig"

# c2glue is shipped separately in the base RouterOS package.
for symbol in c2_glue_reg c2_glue_unreg c2_glue_xmit; do
    printf '0x00000000\t%s\tc2glue\tEXPORT_SYMBOL\t\n' "$symbol"
done > "$src/c2.symvers"
bp=(make -C "$src" ARCH=arm64 KLIB_BUILD="$build/obj" KBUILD_EXTRA_SYMBOLS="$src/c2.symvers")
"${bp[@]}" usedefconfig
"${bp[@]}" -j"$jobs" modules
mt76=drivers/net/wireless/mediatek/mt76
for module in compat/compat net/wireless/cfg80211 net/mac80211/mac80211 \
              "$mt76/mt76" "$mt76/mt76-connac-lib" "$mt76/mt7915/mt7915e"; do
    "${CROSS_COMPILE}strip" --strip-debug -o "$out/modules/${module##*/}.ko" "$src/$module.ko"
done

"${CROSS_COMPILE}strip" --strip-debug -o "$out/modules/airoha_npu.ko" \
    "$build/obj/drivers/net/ethernet/airoha/airoha_npu.ko"
