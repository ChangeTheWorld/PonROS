#!/bin/sh
set -eu
export PATH=/pckg/option/bin:/bin:/sbin
base=/flash/onutik/webui
web=/home/web/webfig
copy=/ram/webfig
pidfile=/ram/npu-webui-d.pid

[ -f /proc/filesystems ] && grep -qw debugfs /proc/filesystems && mountpoint -q /sys/kernel/debug 2>/dev/null || mount -t debugfs debugfs /sys/kernel/debug || :
if ! grep -q " $web " /proc/mounts || ! [ "$copy" -ef "$web" ]; then
    mkdir -p "$copy"
    cp -a "$web/." "$copy/"
    for asset in npu-cockpit.css npu-cockpit.js npu.html pon.html firmware.html; do
        cp "$base/assets/$asset" "$copy/"
    done
    if ! grep -q 'npu-cockpit.css' "$copy/index.html"; then
        sed -i 's|</head>|<link rel="stylesheet" href="npu-cockpit.css"></head>|' "$copy/index.html"
    fi
    if ! grep -q 'npu-cockpit.js' "$copy/index.html"; then
        echo '<script src="npu-cockpit.js" defer></script>' >> "$copy/index.html"
    fi
    for ext in css js; do
        asset="npu-cockpit.$ext"
        hash=$(sha256sum "$copy/$asset" | cut -c1-12)
        sed -i "s|$asset\"|$asset?v=$hash\"|g" "$copy"/*.html
    done
    mount --bind "$copy" "$web"
fi

if [ -s "$pidfile" ]; then
    read -r pid < "$pidfile"
    case "$pid" in
        ''|*[!0-9]*) ;;
        *) if [ "/proc/$pid/exe" -ef "$base/npu-webui-d" ]; then
               kill "$pid" || :
               sleep 1
           fi ;;
    esac
fi
firmware=/flash/onutik/wifi/firmware/airoha/en7581_MT7916_npu_rv32.bin
[ -r "$firmware" ] || firmware=/flash/onutik/wifi/firmware/zte/zx279133-npu.bin
if [ -r "$firmware" ]; then
    export NPU_SHA256="$(sha256sum "$firmware" | cut -c1-12)"
fi
setsid "$base/npu-webui-d" -p 8088 </dev/null >/ram/npu-webui-d.log 2>&1 &
echo $! > "$pidfile"
