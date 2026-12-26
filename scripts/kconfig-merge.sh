#!/usr/bin/env bash
set -euo pipefail
src=$1
obj=$2
shift 2
mkdir -p "$obj"
"$src/scripts/kconfig/merge_config.sh" -m -O "$obj" "$@"
make -C "$src" O="$obj" ARCH=arm64 CROSS_COMPILE="${CROSS_COMPILE:-}" olddefconfig
for required in ROUTEROS_725_ABI=y ARM64_4K_PAGES=y ARM64_VA_BITS=48 NR_CPUS=128 \
                BRIDGE=m BRIDGE_NETFILTER=m STP=y INET6_TUNNEL=y BLK_DEV_RAM=y; do
    grep -Fxq "CONFIG_$required" "$obj/.config" || { echo "Missing $required" >&2; exit 1; }
done
for disabled in EFI MODVERSIONS TRIM_UNUSED_KSYMS; do
    grep -Fxq "# CONFIG_$disabled is not set" "$obj/.config" || { echo "Disable $disabled" >&2; exit 1; }
done
