#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-only
#
# Usage: mkramboot-disk.sh [--autorun FILE] [--split-ubi DIR] OUTPUT DISK_MB PREINIT FLASH_MODULE MAIN_NPK [EXTRA_NPK ...]
set -euo pipefail
export PATH="$PATH:/usr/sbin:/sbin"
AUTORUN_SCR=""
SPLIT_DIR=""
while (( $# )); do
	case "$1" in
		--autorun) AUTORUN_SCR=$2 ;;
		--split-ubi) SPLIT_DIR=$2 ;;
		*) break ;;
	esac
	shift 2
done
INITRAMFS_OUT=$1
DISK_MB=$2
PREINIT=$3
FLASH_MODULE=$4
MAIN_NPK=$5
shift 5

WORK="$(mktemp -d "$(dirname "$INITRAMFS_OUT")/.work.XXXXXX")"
trap 'rm -rf "$WORK"' EXIT

echo "[1/3] Extracting stage-2 initrd from $(basename "$MAIN_NPK")..."
python3 - "$MAIN_NPK" "$WORK/stage2.cpio" <<'PY'
import lzma, struct, sys, zlib

npk_data = open(sys.argv[1], "rb").read()
out_cpio = sys.argv[2]

# Parse NPK parts to find FILE_CONTAINER (0x04) -> boot/kernel -> 2nd XZ stream
pos = 8
fc_raw = None
while pos + 6 <= len(npk_data):
    pid, plen = struct.unpack_from("<HI", npk_data, pos)
    pos += 6
    pdata = npk_data[pos:pos + plen]
    pos += plen
    if pid == 0x04:
        fc_raw = zlib.decompress(pdata)
        break

if fc_raw is None:
    raise RuntimeError("NPK FILE_CONTAINER (0x04) not found")

# Locate boot/kernel inside FILE_CONTAINER
marker = b"boot/kernel"
idx = fc_raw.find(marker)
if idx == -1:
    raise RuntimeError("boot/kernel not found in FILE_CONTAINER")
# NpkFileItem layout before name: ... [data_len:4][name_len:2][name] -> data follows name
klen = struct.unpack_from("<I", fc_raw, idx - 6)[0]
koff = idx + len(marker)
kdata = fc_raw[koff:koff + klen]

XZ_HDR = b"\xFD7zXZ\x00\x00\x01"
XZ_FTR = b"\x00\x00\x00\x00\x01\x59\x5A"
s0 = kdata.find(XZ_HDR)
e0 = kdata.find(XZ_FTR, s0) + len(XZ_FTR)
s1 = kdata.find(XZ_HDR, e0)
e1 = kdata.find(XZ_FTR, s1) + len(XZ_FTR)
if s1 == -1:
    raise RuntimeError("Second XZ stream (initrd) not found in boot/kernel")

open(out_cpio, "wb").write(lzma.decompress(kdata[s1:e1]))
PY

echo "[2/3] Building sparse ${DISK_MB} MiB CHR RAM disk image..."
ROS_ROOT="$WORK/ros_part"
mkdir -p "$ROS_ROOT/var/pdb/system" "$ROS_ROOT/boot" "$ROS_ROOT/rw/disk"
cp "$MAIN_NPK" "$ROS_ROOT/var/pdb/system/image"

for extra in "$@"; do
	[[ -f "$extra" ]] || { echo "ERROR: extra npk not found: $extra" >&2; exit 1; }
	bn="$(basename "$extra")"
	pkg="${bn%%-[0-9]*}"
	mkdir -p "$ROS_ROOT/var/pdb/$pkg"
	cp "$extra" "$ROS_ROOT/var/pdb/$pkg/image"
done

mkdir -p "$ROS_ROOT/ponros/bin"
cat > "$ROS_ROOT/ponros/version.txt" <<EOF
DIST=PonROS
VERSION=${ROS_VERSION:-7.25.3}
BUILD=${PONROS_BUILD_TAG:-$(git rev-parse --short HEAD 2>/dev/null || echo dev)}
BOARD=${PROFILE:-unknown}
TARGET=${TARGET:-unknown}
BUILT_AT=$(date -u +%Y-%m-%dT%H:%M:%SZ)
EOF
install -m 0755 "$(dirname "$PREINIT")/ponros-persist-d" "$ROS_ROOT/ponros/bin/"
if [[ -n ${ROS_SERVICE_DIR:-} && -s $ROS_SERVICE_DIR/modules.order ]]; then
	while read -r object; do
		module="$ROS_SERVICE_DIR/${object##*/}"
		module="${module%.o}.ko"
		dir="$ROS_ROOT/ponros/modules/7.4.0/kernel/net/netfilter"
		case ${module##*/} in
			nf_nat_h323.ko|nf_nat_pptp.ko) dir="${dir%/*}/ipv4/netfilter" ;;
		esac
		mkdir -p "$dir"
		install -m 0644 "$module" "$dir/"
	done < "$ROS_SERVICE_DIR/modules.order"
fi
install -m 0755 ros/files/rc.local "$ROS_ROOT/ponros/rc.local"
printf '#!/bin/sh\nexec /flash/ponros/rc.local\n' > "$ROS_ROOT/rw/disk/rc.local"
chmod 0755 "$ROS_ROOT/rw/disk/rc.local"
if [[ -n "${WIFI_PAYLOAD:-}" ]]; then
	cp -a "$WIFI_PAYLOAD" "$ROS_ROOT/ponros/wifi"
fi
if [[ -n "${EN8811H_FIRMWARE_PAYLOAD:-}" ]]; then
	mkdir -p "$ROS_ROOT/ponros/wifi/firmware/airoha"
	cp -a "$EN8811H_FIRMWARE_PAYLOAD/airoha/." "$ROS_ROOT/ponros/wifi/firmware/airoha/"
fi
if [[ -n "${ZTE_FIRMWARE_PAYLOAD:-}" ]]; then
	mkdir -p "$ROS_ROOT/ponros/wifi/firmware"
	cp -a "$ZTE_FIRMWARE_PAYLOAD/." "$ROS_ROOT/ponros/wifi/firmware/"
fi
if [[ -n "${PON_PAYLOAD:-}" ]]; then
	cp -a "$PON_PAYLOAD" "$ROS_ROOT/ponros/pon"
	if [[ -d "$ROS_ROOT/ponros/wifi/firmware/airoha" ]]; then
		ln -s ../../../pon/firmware/airoha/en7572 "$ROS_ROOT/ponros/wifi/firmware/airoha/en7572"
	fi
fi
if [[ -n "${WEBUI_PAYLOAD:-}" ]]; then
	cp -a "$WEBUI_PAYLOAD" "$ROS_ROOT/ponros/webui"
fi
if [[ -n "$AUTORUN_SCR" ]]; then
	[[ -f "$AUTORUN_SCR" ]] || { echo "ERROR: autorun script not found: $AUTORUN_SCR" >&2; exit 1; }
	install -m 0644 "$AUTORUN_SCR" "$ROS_ROOT/rw/autorun.scr"
fi

DISK_IMG="$WORK/ros_disk.img"
truncate -s "${DISK_MB}M" "$DISK_IMG"
TOTAL_SECTORS=$(( DISK_MB * 2048 ))
P2_START=65536
P2_END=$(( (TOTAL_SECTORS - 4096) / 8 * 8 - 1 ))
P2_SECTORS=$(( P2_END - P2_START + 1 ))
P2_BYTES=$(( P2_SECTORS * 512 ))

sgdisk --set-alignment=1 \
	--new=1:34:65535 --typecode=1:EF00 --change-name=1:"RouterOS Boot" \
	--new=2:${P2_START}:${P2_END} --typecode=2:8300 --change-name=2:"RouterOS" \
	--hybrid=1:2:EE \
	"$DISK_IMG" >/dev/null

# Enable CHR mode (offset 336 = 0x01), active boot flag (446 = 0x80), Linux type (450 = 0x83)
printf '\x01' | dd of="$DISK_IMG" bs=1 seek=336 conv=notrunc status=none
printf '\x80' | dd of="$DISK_IMG" bs=1 seek=446 conv=notrunc status=none
printf '\x83' | dd of="$DISK_IMG" bs=1 seek=450 conv=notrunc status=none

# Stage two mounts partition one as VFAT even on direct kernel boots.
truncate -s "$(( (P2_START - 34) * 512 ))" "$WORK/p1.fat"
mkfs.fat -F 16 -n ROSBOOT "$WORK/p1.fat" >/dev/null
dd if="$WORK/p1.fat" of="$DISK_IMG" bs=512 seek=34 conv=notrunc,sparse status=none

P2_IMG="$WORK/p2.ext4"
truncate -s "$P2_BYTES" "$P2_IMG"
mke2fs -q -t ext4 -F -m 0 -L "RouterOS" -d "$ROS_ROOT" "$P2_IMG"
dd if="$P2_IMG" of="$DISK_IMG" bs=512 seek=${P2_START} conv=notrunc,sparse status=none

pack_initramfs() {
	python3 - "$WORK/stage2.cpio" "$PREINIT" "$1" "$FLASH_MODULE" "$ROS_ROOT/ponros/wifi/firmware" <<'PY' | xz -C crc32 -1 -T0
import sys
from pathlib import Path

orig_cpio = open(sys.argv[1], "rb").read()
preinit_data = open(sys.argv[2], "rb").read()

out = sys.stdout.buffer

def align4(n: int) -> int:
    return (4 - (n % 4)) % 4

def write_newc_entry(name: bytes, mode: int, data: bytes, ino: int, rdev_maj: int = 0, rdev_min: int = 0, nlink: int = 1):
    namesize = len(name) + 1
    hdr = (
        f"070701{ino:08X}{mode:08X}{0:08X}{0:08X}{nlink:08X}{0:08X}"
        f"{len(data):08X}{0:08X}{0:08X}{rdev_maj:08X}{rdev_min:08X}"
        f"{namesize:08X}{0:08X}"
    ).encode("ascii")
    out.write(hdr)
    out.write(name + b"\x00")
    out.write(b"\x00" * align4(110 + namesize))
    if data:
        out.write(data)
        out.write(b"\x00" * align4(len(data)))

# Copy all entries from stage2.cpio except TRAILER!!!, renaming 'init' -> 'init.ros'
pos = 0
found_init = False
max_ino = 1000
while pos + 110 <= len(orig_cpio):
    if orig_cpio[pos:pos + 6] != b"070701":
        raise RuntimeError(f"Invalid CPIO newc magic at {pos}")
    hdr = orig_cpio[pos:pos + 110]
    ino = int(hdr[6:14], 16)
    if ino > max_ino:
        max_ino = ino
    filesize = int(hdr[54:62], 16)
    namesize = int(hdr[94:102], 16)
    name_start = pos + 110
    name = orig_cpio[name_start:name_start + namesize - 1]
    data_start = name_start + namesize + align4(110 + namesize)
    data = orig_cpio[data_start:data_start + filesize]
    pos = data_start + filesize + align4(filesize)

    if name == b"TRAILER!!!":
        break
    if name in (b"init", b"./init"):
        found_init = True
        new_name = b"init.ros"
        mode = int(hdr[14:22], 16)
        write_newc_entry(new_name, mode, data, ino)
    else:
        # Preserve original entry bytes verbatim (including char/block device rdev)
        out.write(hdr)
        out.write(name + b"\x00")
        out.write(b"\x00" * align4(110 + namesize))
        if filesize:
            out.write(data)
            out.write(b"\x00" * align4(filesize))

if not found_init:
    raise RuntimeError("Stage two /init missing")
write_newc_entry(b"init", 0o100755, preinit_data, max_ino + 1)
if sys.argv[3]:
    write_newc_entry(b"ros_disk.img", 0o100644, Path(sys.argv[3]).read_bytes(), max_ino + 2)
if sys.argv[4]:
    with open(sys.argv[4], "rb") as module:
        write_newc_entry(b"flash-uefi.ko", 0o100600, module.read(), max_ino + 3)
# Built-in drivers probe before preinit can mount the RouterOS disk.
firmware = Path(sys.argv[5])
if firmware.is_dir():
    ino = max_ino + 4
    for directory in ("lib", "lib/firmware"):
        write_newc_entry(directory.encode(), 0o040755, b"", ino, nlink=2)
        ino += 1
    sources = list(firmware.rglob("*"))
    # The runtime tree links this directory into the PON payload.
    if (firmware / "airoha/en7572").is_symlink():
        sources.extend(firmware / f"airoha/en7572/A60993.elf.{ext}" for ext in ("dm", "pm"))
    for source in sorted(sources):
        name = ("lib/firmware/" + str(source.relative_to(firmware))).encode()
        if source.is_dir():
            write_newc_entry(name, 0o040755, b"", ino, nlink=2)
        else:
            write_newc_entry(name, 0o100644, source.read_bytes(), ino)
        ino += 1
write_newc_entry(b"TRAILER!!!", 0, b"", 0)
PY
}

echo "[3/3] Packing composite initramfs.cpio.xz..."
pack_initramfs "$DISK_IMG" > "$WORK/initramfs.cpio.xz"
if [[ -n "$SPLIT_DIR" ]]; then
	# Both boot modes must see the same GPT identifiers and RouterOS payload.
	pack_initramfs "" > "$WORK/initrd.cpio.xz"
	mksquashfs "$DISK_IMG" "$WORK/root" -comp xz -noappend -all-root -root-mode 755 -no-xattrs -no-progress
	mkdir -p "$SPLIT_DIR"
	mv "$WORK/initrd.cpio.xz" "$WORK/root" "$SPLIT_DIR/"
fi
mv "$WORK/initramfs.cpio.xz" "$INITRAMFS_OUT"
ls -lh "$INITRAMFS_OUT"
