#!/usr/bin/env bash
set -euo pipefail

if [[ $(uname -s) != Linux ]]; then
    echo "Run make on a standard Linux host or in a Linux container." >&2
    exit 1
fi

tools=(gcc make git bc bison flex rsync curl xz python3 dtc fdtget fdtput mkimage dumpimage
       unsquashfs sgdisk mkfs.fat mke2fs flock sha256sum patch)
packages=(build-essential git bc bison flex libssl-dev libelf-dev rsync curl
          xz-utils python3 python3-pyelftools device-tree-compiler u-boot-tools
          squashfs-tools gdisk dosfstools e2fsprogs util-linux coreutils patch)
if [[ -n ${CROSS_COMPILE:-} ]]; then
    tools+=("${CROSS_COMPILE}gcc")
    packages+=(gcc-aarch64-linux-gnu binutils-aarch64-linux-gnu libc6-dev-arm64-cross)
fi
if [[ ${1:-} == split-ubi ]]; then
    tools+=(mksquashfs tar)
    packages+=(tar)
elif [[ ${1:-} == test-qemu ]]; then
    tools+=(qemu-system-aarch64)
    packages+=(qemu-system-arm)
fi

missing=()
for tool in "${tools[@]}"; do
    command -v "$tool" >/dev/null || missing+=("$tool")
done
if ! python3 -c 'import elftools' 2>/dev/null; then
    missing+=("python3 module elftools")
fi
if (( ${#missing[@]} )); then
    {
        echo "Missing build prerequisites:"
        printf '  - %s\n' "${missing[@]}"
        echo "On Ubuntu/Debian run:"
        echo "  sudo apt-get update"
        echo "  sudo apt-get install ${packages[*]}"
    } >&2
    exit 1
fi
echo "Linux prerequisites OK (compiler: ${CROSS_COMPILE:-}gcc)"
