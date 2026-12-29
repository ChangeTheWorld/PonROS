#!/bin/sh
set -eu
base=/flash/ponros/pon
export PATH=$base/bin:/pckg/option/bin:/bin:/sbin
conf=${PON_CONF_PATH:-/flash/rw/pon.conf}
pidfile=/ram/airoha-pond.line0.pid
socket=/ram/airoha-pond.line0.sock
logfile=/ram/pon-apply.log
exec 2>"$logfile"
[ -d /sys/bus/i2c/drivers/airoha-en7572 ] || [ -d /sys/bus/i2c/drivers/airoha-paged-bosa ] || exit 1
# Read data only. Never source the UCI file.
option() {
    sed -n "/^[[:space:]]*option[[:space:]]*$1[[:space:]]/ {
        s/^[^']*'\([^']*\)'.*/\1/p
        q
    }" "$conf"
}
mode=$(option mode)
if [ -s "$pidfile" ]; then
    read -r pid < "$pidfile"
    case "$pid" in
        ''|*[!0-9]*) ;;
        *) if [ "/proc/$pid/exe" -ef "$base/bin/airoha-pond" ]; then
               kill "$pid"
               sleep 1
           fi ;;
    esac
    rm -f "$pidfile"
fi
for ctrl in omci0 oam0; do
    [ ! -d "/sys/class/net/$ctrl" ] || pon-link "$ctrl" down
done
driver=/sys/bus/platform/drivers/airoha-xpon
device=1fb64000.ethernet
for path in /sys/bus/platform/devices/*1fb64000*; do
    [ -d "$path" ] && device=${path##*/}
done
case "$mode" in
    ''|disabled)
        # No disabled mode in the xpon ABI. Remove closes BEN and prevents
        # RouterOS from reopening GDM2 while the line is disabled.
        if [ -e "$driver/$device" ]; then
            printf %s "$device" > "$driver/unbind"
        fi
        exit 0 ;;
    xgpon|xgspon) ctrl=omci0 ;;
    epon-10g-1g|epon-10g-10g) ctrl=oam0 ;;
    *) exit 1 ;;
esac
[ -d "$driver" ] || insmod "$base/modules/airoha-xpon.ko"
[ -e "$driver/$device" ] || printf %s "$device" > "$driver/bind"
dev=$(option device)
if [ ! -d "/sys/class/net/$dev/xpon" ]; then
    for dir in /sys/class/net/*/xpon; do
        [ -d "$dir" ] || exit 1
        parent=${dir%/xpon}
        dev=${parent##*/}
        break
    done
fi
if [ "${1:-}" != restart_agent ]; then
    pon-link "$dev" down
    serial=$(option serial_number)
    registration=$(option registration_id)
    ponctl --device "$dev" mode set "$mode"
    ponctl --device "$dev" identity set --serial "${serial:-default}" --registration-id "${registration:-default}"
    pon-link "$dev" up
fi
pon-link "$ctrl" up
rm -f "$socket"
setsid airoha-pond --config "$conf" --socket "$socket" --line line0 </dev/null >/ram/airoha-pond.log 2>&1 &
echo $! > "$pidfile"
i=0
while [ ! -S "$socket" ] && [ "$i" -lt 20 ]; do
    usleep 100000
    i=$((i + 1))
done
if ! airoha-pond status --socket "$socket" --line line0 >/dev/null; then
    [ -f /ram/airoha-pond.log ] && cat /ram/airoha-pond.log >&2
    exit 1
fi
