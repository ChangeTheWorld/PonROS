#!/bin/sh
set -eu
export PATH=/pckg/option/bin:/bin:/sbin
base=/flash/ponros/wifi
firmware=/ram/firmware
cal_size=122880

mkdir -p /ram/pckg
if [ ! -L /ram/pckg/wifi-qcom-be ]; then
    ln -s "$base/wifi-qcom-be" /ram/pckg/wifi-qcom-be
fi

mkdir -p "$firmware/ath12k/QCN9274/hw2.0"
if [ -d "$base/firmware" ]; then
    cp -a "$base/firmware/." "$firmware/"
fi
if [ -f "$base/wifi-qcom-be/lib/bdwlan/regdb.bin" ] && \
   [ ! -f "$firmware/ath12k/QCN9274/hw2.0/regdb.bin" ]; then
    cp "$base/wifi-qcom-be/lib/bdwlan/regdb.bin" "$firmware/ath12k/QCN9274/hw2.0/regdb.bin"
    chmod 0644 "$firmware/ath12k/QCN9274/hw2.0/regdb.bin"
fi
ln -sfn . "$firmware/ath12k/QCN9274/hw2.0/zte-g7715v5"
printf %s "$firmware" > /sys/module/firmware_class/parameters/path
if [ ! -d /sys/kernel/debug/ppe ]; then
    mount -t debugfs debugfs /sys/kernel/debug 2>/dev/null || :
fi

# Resolve the read-only factory partition by MTD name. A missing or malformed
# partition is a normal fallback and leaves ath12k unloaded.
mtd=""
for name in /sys/class/mtd/mtd*/name; do
    [ -r "$name" ] && [ "$(cat "$name")" = wlan ] && { mtd=${name%/name}; break; }
done
if [ -z "$mtd" ]; then
    exit 0
fi
idx=${mtd##*mtd}
mnt=/ram/zte-wlan-cal.$$
mkdir -p "$mnt"
if ! mount -t jffs2 -o ro "mtd:wlan" "$mnt" 2>/dev/null && \
   ! mount -t jffs2 -o ro "/dev/mtdblock$idx" "$mnt" 2>/dev/null; then
    rmdir "$mnt" 2>/dev/null || :
    exit 0
fi

src=""
for candidate in "$mnt/caldata" "$mnt/caldata.bin" \
    "$mnt/qcn9224/caldata" "$mnt/qcn9224/caldata.bin" \
    "$mnt/ath12k/caldata" "$mnt/ath12k/caldata.bin"; do
    if [ -f "$candidate" ] && [ "$(wc -c < "$candidate")" -eq "$cal_size" ]; then
        src=$candidate
        break
    fi
done
if [ -n "$src" ]; then
    cp "$src" "$firmware/ath12k/QCN9274/hw2.0/cal-pci-0000:01:00.0.bin"
    cp "$src" "$firmware/ath12k/QCN9274/hw2.0/board.bin"
    chmod 0644 "$firmware/ath12k/QCN9274/hw2.0/cal-pci-0000:01:00.0.bin" \
               "$firmware/ath12k/QCN9274/hw2.0/board.bin"
fi
umount "$mnt" 2>/dev/null || :
rmdir "$mnt" 2>/dev/null || :
[ -n "$src" ] || exit 0

# Load ath12k only after runtime calibration is staged in /ram/firmware.
moddir="$base/modules"
[ -s "$moddir/qmi_helpers.ko" ] || exit 0
[ -s "$moddir/ath12k.ko" ] || exit 0
[ -s "$moddir/ath12k_wifi7.ko" ] || exit 0
insmod "$moddir/qmi_helpers.ko"
insmod "$moddir/ath12k.ko"
insmod "$moddir/ath12k_wifi7.ko"
