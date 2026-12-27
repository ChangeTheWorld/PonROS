#!/bin/sh
set -eu
export PATH=/pckg/option/bin:/bin:/sbin
base=/flash/ponros/wifi
mkdir -p /ram/pckg
if [ ! -L /ram/pckg/wifi-qcom-be ]; then
    ln -s "$base/wifi-qcom-be" /ram/pckg/wifi-qcom-be
fi
printf %s "$base/firmware" > /sys/module/firmware_class/parameters/path
if [ ! -d /sys/module/airoha_npu ]; then
    # mt7915e imports the NPU transport symbols at module load time.
    /pckg/option/bin/insmod "$base/modules/airoha_npu.ko"
fi
if [ ! -d /sys/kernel/debug/ppe ]; then
    mount -t debugfs debugfs /sys/kernel/debug || :
fi
# The primary HIF times out waiting for the MCU patch semaphore on MSI.
# Select INTx before binding mt7915e on this dedicated root port.
echo 0 > /sys/bus/pci/devices/0001:00:00.0/msi_bus
if [ ! -d /sys/module/c2glue ]; then
    /pckg/option/bin/insmod /lib/modules/5.6.3/misc/c2glue.ko
fi
if [ ! -d /sys/module/c2 ]; then
    /pckg/option/bin/insmod /pckg/wifi/lib/modules/5.6.3/misc/c2.ko
fi
for module in compat cfg80211 mac80211 mt76 mt76-connac-lib mt7915e; do
    if [ ! -d "/sys/module/$(printf %s "$module" | tr - _)" ]; then
        set --
        if [ "$module" = mt7915e ]; then
            set -- wed_enable=1 npu_enable=1
        fi
        /pckg/option/bin/insmod "$base/modules/$module.ko" "$@"
    fi
done
