#!/usr/bin/env bash
set -euo pipefail
cache=$1/airoha
build=$2
url=https://gitlab.com/kernel-firmware/linux-firmware/-/raw/20261019/airoha
mkdir -p "$cache" "$build/firmware/airoha"

stage() (
    local name=$1 hash=$2
    local file="$cache/$name" tmp="$cache/$name.$$"
    if [[ ! -f "$file" ]]; then
        trap 'rm -f "$tmp"' EXIT
        curl -fL --retry 3 "$url/$name" -o "$tmp"
        echo "$hash  $tmp" | sha256sum -c -
        mv "$tmp" "$file"
    fi
    echo "$hash  $file" | sha256sum -c -
    install -m 0644 "$file" "$build/firmware/airoha/"
)

stage EthMD32.dm.bin 874982b88330112c376e484cdce114cf2e1476ccbb901c87f80882f127ffb90f
stage EthMD32.DSP.bin 3e4699ec709c836d5fce7c91bc5d205beb54aea326c4b70c7050b355784cbebd
printf 'CONFIG_EXTRA_FIRMWARE_DIR="%s/firmware"\n' "$build" > "$build/firmware.config"
