#!/bin/sh
set -eu
export PATH=/pckg/option/bin:/bin:/sbin
base=/flash/onutik/wifi
mkdir -p /ram/pckg
if [ ! -L /ram/pckg/wifi-qcom-be ]; then
    ln -s "$base/wifi-qcom-be" /ram/pckg/wifi-qcom-be
fi
printf %s "$base/firmware" > /sys/module/firmware_class/parameters/path
if [ ! -d /sys/kernel/debug/ppe ]; then
    mount -t debugfs debugfs /sys/kernel/debug || :
fi
