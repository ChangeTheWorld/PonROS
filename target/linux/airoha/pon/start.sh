#!/bin/sh
set -eu
export PATH=/pckg/option/bin:/bin:/sbin
base=/flash/ponros/pon
node=/proc/device-tree/soc/ethernet@1fb64000
[ -f "$node/status" ] && [ "$(tr -d '\000' < "$node/status")" = okay ] || exit 0
umask 077
mkdir -p /flash/rw
[ -f /flash/rw/pon.conf ] || cp "$base/pon.conf.default" /flash/rw/pon.conf
fw=$base/firmware
if [ -d /flash/ponros/wifi/firmware/airoha/en7572 ]; then
    fw=/flash/ponros/wifi/firmware
fi
printf %s "$fw" > /sys/module/firmware_class/parameters/path
for module in airoha-pon-frontend-core airoha-paged-bosa airoha-en7572; do
    [ -d "/sys/module/$(echo "$module" | tr - _)" ] || insmod "$base/modules/$module.ko"
done
exec /pckg/option/bin/sh "$base/apply.sh"
