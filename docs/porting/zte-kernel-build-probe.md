# ZTE 7.4 kernel build probe

- Base kernel: Enceka/kernel-onutik@6a8d1f0938d8a59763836833ca5e4c9eda288af7
- ZTE patch source: OpenONU/OpenONU@aef5fc5599e4bac2e1719e279bd0cce956f18c8a
- Patching: total=89 applied=54 skipped=35 unexpected_failed=0
- Patches skipped (need manual resolution):
- 170-nvmem-sr1010-tags.patch
- 190-mtd-sr1010-spinand.patch
- 264-mtd-of-concat-driver.patch
- 265-mtd-ubi-auto-rootfs-ubiblock.patch
- 266-net-phy-skip-MMD30-for-RTL8221B-when-reading-C45-IDs.patch
- 300-netfilter-flowtable-lifecycle.patch
- 315-netfilter-skip-unused-upper-device-accounting.patch (dry-run rejected)
- 316-netfilter-client-conntrack-quota.patch
- 317-netfilter-flowtable-sqm-learn.patch
- 318-netfilter-l1-l2-funnel-tuning.patch
- 319-netfilter-flowtable-tunnel-offload.patch
- 321-net-wifi-npu-direct-fastpath.patch (dry-run rejected)
- 369-net-bridge-export-fdb-replay-and-stp-rcu.patch
- 428-net-zx279133-wifi-woe-offload.patch (dry-run rejected)
- 431-net-zx279133-10gbaser-qmg32b-companion.patch (dry-run rejected)
- 432-net-zx279133-qca-woe-offload.patch (dry-run rejected)
- 435-net-zx279133-usb-wan-npu-offload.patch (dry-run rejected)
- 722-net-zx279133-l2br-epon-untagged.patch (dry-run rejected)
- 723-net-zx279132-g7615-wired-bringup.patch (dry-run rejected)
- 724-net-zx279133-dsa-bridge-vlan-offload.patch (dry-run rejected)
- 726-net-zx279133-zx201-hw-csum.patch (dry-run rejected)
- 727-net-zx279133-sqm-queue-stats.patch (dry-run rejected)
- 728-net-zx279133-rtl8221b-serdes-sopc-fix.patch
- 729-net-zx279132-g7615-coldboot-ppu-prolog.patch (dry-run rejected)
- 730-net-zx279133-expose-zx201-uni57-as-lan1.patch (dry-run rejected)
- 732-net-zx279133-sqm-pon-shaper-red-ctrl-q0.patch (dry-run rejected)
- 733-net-zx279133-sgmii-post-switch-rearm.patch (dry-run rejected)
- 734-net-zx279133-rtl8221b-xmac0-link-fix.patch (dry-run rejected)
- 735-net-zx279133-ppu-slot-replan.patch (dry-run rejected)
- 736-netfilter-flowtable-stacked-tunnel-gso-sqm.patch
- 737-net-zx279133-v3-zfp-debrand-phy-pon-tnl-mesh.patch (dry-run rejected)
- 738-net-zx279133-gpon-dual-bob-and-omci-crc.patch (dry-run rejected)
- 739-net-zx279133-fttr-uni56-datapath.patch (dry-run rejected)
- 740-net-zx279133-native-multicast-offload.patch (dry-run rejected)
- 741-net-zx279132-g7615-wan-lan-up-port.patch (dry-run rejected)
- Build exit code: 0
- Kernel release: 7.4.0+
- Result: **Image and zx279133-star-sg350h.dtb built successfully**
- Image: 23990784 bytes
- DTB: 23801 bytes

## Config sanity check
CONFIG_ROUTEROS_COMPAT=y
CONFIG_SERIAL_EARLYCON=y
# CONFIG_SERIAL_8250 is not set
# CONFIG_SERIAL_AMBA_PL010 is not set
CONFIG_SERIAL_AMBA_PL011=y
CONFIG_SERIAL_AMBA_PL011_CONSOLE=y
# CONFIG_SERIAL_EARLYCON_SEMIHOST is not set
# CONFIG_SERIAL_MAX3100 is not set
# CONFIG_SERIAL_MAX310X is not set
# CONFIG_SERIAL_UARTLITE is not set
CONFIG_SERIAL_CORE=y
CONFIG_SERIAL_CORE_CONSOLE=y
# CONFIG_SERIAL_JSM is not set
# CONFIG_SERIAL_SIFIVE is not set
# CONFIG_SERIAL_SCCNXP is not set
# CONFIG_SERIAL_SC16IS7XX is not set
# CONFIG_SERIAL_ALTERA_JTAGUART is not set
# CONFIG_SERIAL_ALTERA_UART is not set
# CONFIG_SERIAL_XILINX_PS_UART is not set
# CONFIG_SERIAL_ARC is not set
# CONFIG_SERIAL_RP2 is not set
CONFIG_SERIAL_FSL_LPUART=y
CONFIG_SERIAL_FSL_LPUART_CONSOLE=y
CONFIG_SERIAL_FSL_LINFLEXUART=y
CONFIG_SERIAL_FSL_LINFLEXUART_CONSOLE=y
# CONFIG_SERIAL_CONEXANT_DIGICOLOR is not set
# CONFIG_SERIAL_SPRD is not set
# CONFIG_SERIAL_NONSTANDARD is not set
# CONFIG_SERIAL_DEV_BUS is not set
CONFIG_PINCTRL_ZX279133=y
CONFIG_COMMON_CLK_ZX279133=y

## Last 500 lines of build log
```text
  AR      drivers/media/platform/amlogic/c3/mipi-adapter/built-in.a
  AR      drivers/media/platform/amlogic/c3/mipi-csi2/built-in.a
  AR      drivers/media/platform/amlogic/c3/built-in.a
  AR      drivers/media/platform/amlogic/meson-ge2d/built-in.a
  AR      drivers/media/platform/amlogic/built-in.a
  AR      drivers/media/platform/amphion/built-in.a
  AR      drivers/media/platform/arm/mali-c55/built-in.a
  AR      drivers/media/platform/arm/built-in.a
  AR      drivers/media/platform/aspeed/built-in.a
  AR      drivers/media/platform/atmel/built-in.a
  AR      drivers/media/platform/broadcom/built-in.a
  AR      drivers/media/platform/cadence/built-in.a
  AR      drivers/media/platform/chips-media/coda/built-in.a
  AR      drivers/media/platform/chips-media/wave5/built-in.a
  AR      drivers/media/platform/chips-media/built-in.a
  AR      drivers/media/platform/dreamchip/rppx1/built-in.a
  AR      drivers/media/platform/dreamchip/built-in.a
  AR      drivers/media/platform/imagination/built-in.a
  AR      drivers/media/platform/intel/built-in.a
  AR      drivers/media/platform/marvell/built-in.a
  AR      drivers/media/platform/mediatek/jpeg/built-in.a
  AR      drivers/media/platform/mediatek/mdp/built-in.a
  AR      drivers/media/platform/mediatek/vcodec/common/built-in.a
  AR      drivers/media/platform/mediatek/vcodec/encoder/built-in.a
  AR      drivers/media/platform/mediatek/vcodec/decoder/built-in.a
  CC      drivers/usb/chipidea/ci_hdrc_usb2.o
  AR      drivers/media/platform/mediatek/vcodec/built-in.a
  AR      drivers/media/platform/mediatek/vpu/built-in.a
  AR      drivers/media/platform/mediatek/mdp3/built-in.a
  AR      drivers/media/platform/mediatek/built-in.a
  AR      drivers/media/platform/microchip/built-in.a
  AR      drivers/media/platform/nuvoton/built-in.a
  AR      drivers/media/platform/nvidia/tegra-vde/built-in.a
  AR      drivers/media/platform/nvidia/built-in.a
  AR      drivers/media/platform/nxp/dw100/built-in.a
  AR      drivers/media/platform/nxp/imx-jpeg/built-in.a
  AR      drivers/media/platform/nxp/imx8-isi/built-in.a
  AR      drivers/media/platform/nxp/built-in.a
  AR      drivers/media/platform/qcom/camss/built-in.a
  AR      drivers/media/platform/qcom/iris/built-in.a
  AR      drivers/media/platform/qcom/venus/built-in.a
  AR      drivers/media/platform/qcom/built-in.a
  AR      drivers/media/platform/raspberrypi/pisp_be/built-in.a
  AR      drivers/media/platform/raspberrypi/rp1-cfe/built-in.a
  AR      drivers/media/platform/raspberrypi/built-in.a
  AR      drivers/media/platform/renesas/rcar-isp/built-in.a
  AR      drivers/media/platform/renesas/rcar-vin/built-in.a
  AR      drivers/media/platform/renesas/rzg2l-cru/built-in.a
  AR      drivers/media/platform/renesas/rzv2h-ivc/built-in.a
  AR      drivers/media/platform/renesas/vsp1/built-in.a
  AR      drivers/media/platform/renesas/built-in.a
  AR      drivers/media/platform/rockchip/rga/built-in.a
  AR      drivers/media/platform/rockchip/rkcif/built-in.a
  AR      drivers/media/platform/rockchip/rkisp1/built-in.a
  AR      drivers/media/platform/rockchip/rkvdec/built-in.a
  AR      drivers/media/platform/rockchip/built-in.a
  AR      drivers/media/platform/samsung/exynos-gsc/built-in.a
  AR      drivers/media/platform/samsung/exynos4-is/built-in.a
  AR      drivers/media/platform/samsung/s3c-camif/built-in.a
  AR      drivers/media/platform/samsung/s5p-g2d/built-in.a
  AR      drivers/media/platform/samsung/s5p-jpeg/built-in.a
  AR      drivers/media/platform/samsung/s5p-mfc/built-in.a
  AR      drivers/media/platform/samsung/built-in.a
  AR      drivers/media/platform/st/sti/bdisp/built-in.a
  AR      drivers/media/platform/st/sti/delta/built-in.a
  AR      drivers/media/platform/st/sti/hva/built-in.a
  AR      drivers/media/platform/st/stm32/built-in.a
  AR      drivers/media/platform/st/built-in.a
  AR      drivers/media/platform/sunxi/sun4i-csi/built-in.a
  AR      drivers/media/platform/sunxi/sun6i-csi/built-in.a
  AR      drivers/media/platform/sunxi/sun6i-mipi-csi2/built-in.a
  AR      drivers/media/platform/sunxi/sun8i-a83t-mipi-csi2/built-in.a
  AR      drivers/media/platform/sunxi/sun8i-di/built-in.a
  AR      drivers/media/platform/sunxi/sun8i-rotate/built-in.a
  AR      drivers/media/platform/sunxi/built-in.a
  AR      drivers/media/platform/synopsys/hdmirx/built-in.a
  AR      drivers/media/platform/synopsys/built-in.a
  AR      drivers/media/platform/ti/am437x/built-in.a
  AR      drivers/media/platform/ti/cal/built-in.a
  AR      drivers/media/platform/ti/vpe/built-in.a
  AR      drivers/media/platform/ti/davinci/built-in.a
  AR      drivers/media/platform/ti/j721e-csi2rx/built-in.a
  AR      drivers/media/platform/ti/omap/built-in.a
  AR      drivers/media/platform/ti/omap3isp/built-in.a
  AR      drivers/media/platform/ti/built-in.a
  AR      drivers/media/platform/verisilicon/built-in.a
  AR      drivers/media/platform/via/built-in.a
  AR      drivers/media/platform/xilinx/built-in.a
  AR      drivers/media/platform/built-in.a
  AR      drivers/media/pci/ttpci/built-in.a
  AR      drivers/media/pci/b2c2/built-in.a
  AR      drivers/media/pci/pluto2/built-in.a
  AR      drivers/media/pci/dm1105/built-in.a
  AR      drivers/media/pci/pt1/built-in.a
  CC      drivers/usb/chipidea/ci_hdrc_msm.o
  AR      drivers/media/pci/pt3/built-in.a
  AR      drivers/media/pci/mantis/built-in.a
  AR      drivers/media/pci/ngene/built-in.a
  AR      drivers/media/pci/ddbridge/built-in.a
  AR      drivers/media/pci/saa7146/built-in.a
  AR      drivers/media/pci/smipcie/built-in.a
  AR      drivers/media/pci/netup_unidvb/built-in.a
  AR      drivers/media/pci/intel/ipu3/built-in.a
  AR      drivers/media/pci/intel/ivsc/built-in.a
  AR      drivers/media/pci/intel/built-in.a
  AR      drivers/media/pci/built-in.a
  AR      drivers/media/usb/b2c2/built-in.a
  AR      drivers/media/usb/dvb-usb/built-in.a
  AR      drivers/media/usb/dvb-usb-v2/built-in.a
  AR      drivers/media/usb/s2255/built-in.a
  AR      drivers/media/usb/siano/built-in.a
  CC      drivers/usb/typec/tcpm/tcpci.o
  AR      drivers/media/usb/ttusb-budget/built-in.a
  AR      drivers/media/usb/ttusb-dec/built-in.a
  AR      drivers/media/usb/built-in.a
  AR      drivers/media/mmc/siano/built-in.a
  AR      drivers/media/mmc/built-in.a
  AR      drivers/media/firewire/built-in.a
  AR      drivers/media/spi/built-in.a
  AR      drivers/media/test-drivers/built-in.a
  AR      drivers/media/built-in.a
  CC      net/mptcp/protocol.o
  CC      drivers/usb/chipidea/ci_hdrc_npcm.o
  AR      drivers/usb/typec/tcpm/built-in.a
  AR      drivers/usb/typec/mux/built-in.a
  CC      drivers/usb/typec/class.o
  CC      drivers/usb/chipidea/ci_hdrc_pci.o
  CC      net/mac80211/key.o
  CC      drivers/usb/chipidea/usbmisc_imx.o
  CC      drivers/usb/typec/mux.o
  CC      drivers/usb/chipidea/ci_hdrc_imx.o
  CC      drivers/usb/typec/bus.o
  CC      net/mac80211/util.o
  CC      net/mptcp/subflow.o
  CC      drivers/usb/typec/pd.o
  CC      drivers/usb/chipidea/ci_hdrc_tegra.o
  CC      drivers/usb/typec/retimer.o
  AR      drivers/usb/chipidea/built-in.a
  AR      drivers/pps/clients/built-in.a
  CC      drivers/pps/pps.o
  CC      drivers/usb/typec/mode_selection.o
  AR      drivers/usb/typec/built-in.a
  CC      drivers/usb/roles/class.o
  CC      drivers/pps/kapi.o
  CC      net/mptcp/options.o
  AR      drivers/usb/roles/built-in.a
  AR      drivers/usb/built-in.a
  CC      drivers/pps/sysfs.o
  CC      net/devres.o
  CC      net/mac80211/parse.o
  AR      drivers/pps/built-in.a
  CC      drivers/ptp/ptp_clock.o
  CC      net/mptcp/token.o
  AR      drivers/power/reset/built-in.a
  CC      drivers/power/sequencing/core.o
  CC      drivers/ptp/ptp_chardev.o
  CC      net/mptcp/crypto.o
  CC      net/mac80211/wme.o
  AR      drivers/power/sequencing/built-in.a
  CC      drivers/power/supply/power_supply_core.o
  CC      drivers/ptp/ptp_sysfs.o
  CC      net/mptcp/ctrl.o
  CC      drivers/power/supply/power_supply_sysfs.o
  CC      net/mac80211/chan.o
  CC      drivers/ptp/ptp_vclock.o
  CC      drivers/power/supply/power_supply_hwmon.o
  CC      drivers/ptp/ptp_kvm_arm.o
  CC      drivers/ptp/ptp_kvm_common.o
  AR      drivers/power/supply/built-in.a
  AR      drivers/power/built-in.a
  CC      net/socket.o
  CC      net/mptcp/pm.o
  CC      drivers/ptp/ptp_vmclock.o
  CC      net/mac80211/ap.o
  AR      drivers/ptp/built-in.a
  CC      drivers/hwmon/hwmon.o
  CC      net/mptcp/diag.o
  AR      drivers/thermal/broadcom/built-in.a
  AR      drivers/thermal/renesas/built-in.a
  AR      drivers/thermal/samsung/built-in.a
  AR      drivers/thermal/intel/built-in.a
  AR      drivers/thermal/st/built-in.a
  CC      net/mac80211/trace.o
  AR      drivers/thermal/qcom/built-in.a
  AR      drivers/thermal/tegra/built-in.a
  AR      drivers/thermal/mediatek/built-in.a
  AR      drivers/thermal/spacemit/built-in.a
  CC      drivers/thermal/thermal_core.o
  CC      net/mptcp/mib.o
  CC      drivers/hwmon/tmi7604-pse.o
  CC      net/mptcp/pm_netlink.o
  CC      drivers/hwmon/zx279133-pvt.o
  CC      drivers/thermal/thermal_sysfs.o
  AR      drivers/hwmon/built-in.a
  CC      drivers/thermal/thermal_trip.o
  CC      net/mac80211/mlme.o
  CC      drivers/thermal/thermal_helpers.o
  CC      net/mptcp/sockopt.o
  CC      drivers/thermal/thermal_thresholds.o
  CC      drivers/thermal/thermal_hwmon.o
  CC      drivers/thermal/thermal_of.o
  CC      net/mptcp/pm_userspace.o
  CC      drivers/thermal/gov_step_wise.o
  AR      drivers/thermal/built-in.a
  CC      drivers/opp/core.o
  CC      net/mptcp/fastopen.o
  CC      drivers/opp/cpu.o
  CC      net/mptcp/sched.o
  CC      net/compat.o
  CC      drivers/opp/of.o
  CC      net/mac80211/tdls.o
  CC      net/mptcp/mptcp_pm_gen.o
  AR      drivers/opp/built-in.a
  CC      drivers/cpufreq/cpufreq.o
  CC      drivers/cpuidle/governors/ladder.o
  CC      drivers/cpuidle/governors/menu.o
  CC      net/mptcp/pm_kernel.o
  CC      net/mac80211/ocb.o
  AR      drivers/cpuidle/governors/built-in.a
  CC      drivers/cpuidle/cpuidle.o
  CC      drivers/cpufreq/freq_table.o
  CC      drivers/cpuidle/driver.o
  CC      net/mptcp/syncookies.o
  CC      net/mac80211/airtime.o
  CC      drivers/cpufreq/cpufreq_stats.o
  CC      drivers/cpuidle/governor.o
  CC      drivers/cpufreq/cpufreq_performance.o
  CC      drivers/cpuidle/sysfs.o
  CC      net/mptcp/mptcp_diag.o
  CC      drivers/cpufreq/cpufreq_userspace.o
  CC      drivers/cpuidle/dt_idle_states.o
  CC      drivers/cpufreq/cpufreq_governor_attr_set.o
  CC      drivers/cpuidle/dt_idle_genpd.o
  CC      drivers/cpufreq/cpufreq-dt.o
  AR      net/mptcp/built-in.a
  CC      drivers/mmc/core/core.o
  CC      net/mac80211/eht.o
  CC      drivers/cpuidle/cpuidle-psci.o
  CC      drivers/cpufreq/cpufreq-dt-platdev.o
  AR      drivers/cpufreq/built-in.a
  CC      net/sysctl_net.o
  CC      drivers/cpuidle/cpuidle-psci-domain.o
  CC      net/mac80211/uhr.o
  CC      drivers/mmc/core/bus.o
  AR      drivers/cpuidle/built-in.a
  CC      drivers/mmc/host/mmci.o
  AR      drivers/ufs/built-in.a
  CC      net/mac80211/nan.o
  CC      drivers/mmc/core/host.o
  CC      drivers/mmc/host/mmci_stm32_sdmmc.o
  AR      drivers/firmware/arm_ffa/built-in.a
  CC      drivers/firmware/arm_rmm/rsi.o
  CC      drivers/mmc/host/sdhci.o
  CC      drivers/mmc/core/mmc.o
  CC      net/mac80211/pm.o
  AR      drivers/firmware/arm_rmm/built-in.a
  AR      drivers/firmware/arm_scmi/built-in.a
  AR      drivers/firmware/broadcom/built-in.a
  AR      drivers/firmware/cirrus/test/built-in.a
  AR      drivers/firmware/cirrus/built-in.a
  AR      drivers/firmware/meson/built-in.a
  AR      drivers/firmware/microchip/built-in.a
  CC      drivers/firmware/efi/libstub/alignedmem.o
  CC      drivers/firmware/efi/libstub/arm64-stub.o
  CC      drivers/mmc/core/mmc_ops.o
  CC      net/mac80211/rc80211_minstrel_ht.o
  CC      drivers/firmware/efi/libstub/arm64.o
  CC      drivers/mmc/core/sd.o
  CC      drivers/mmc/host/sdhci-uhs2.o
  CC      drivers/firmware/efi/libstub/bli.o
  CC      drivers/firmware/efi/libstub/efi-stub-entry.o
  CC      drivers/mmc/core/sd_ops.o
  CC      drivers/mmc/host/sdhci-pci-core.o
  CC      net/mac80211/wbrf.o
  CC      drivers/firmware/efi/libstub/efi-stub-helper.o
  CC      drivers/mmc/core/sdio.o
  CC      drivers/firmware/efi/libstub/efi-stub.o
  AR      net/mac80211/built-in.a
  AR      net/built-in.a
  AR      drivers/crypto/stm32/built-in.a
  AR      drivers/crypto/inside-secure/eip93/built-in.a
  AR      drivers/crypto/inside-secure/built-in.a
  AR      drivers/crypto/xilinx/built-in.a
  AR      drivers/crypto/hisilicon/built-in.a
  AR      drivers/crypto/intel/keembay/built-in.a
  AR      drivers/crypto/intel/ixp4xx/built-in.a
  AR      drivers/crypto/intel/built-in.a
  AR      drivers/crypto/starfive/built-in.a
  AR      drivers/crypto/cavium/built-in.a
  AR      drivers/crypto/ti/built-in.a
  CC      drivers/crypto/zte/zx279133-ipsec.o
  CC      drivers/mmc/host/sdhci-pci-o2micro.o
  CC      drivers/mmc/core/sdio_ops.o
  CC      drivers/firmware/efi/libstub/fdt.o
  CC      drivers/mmc/host/sdhci-pci-arasan.o
  CC      drivers/mmc/core/sdio_bus.o
  CC      drivers/firmware/efi/libstub/file.o
  CC      drivers/mmc/host/sdhci-pci-dwc-mshc.o
  CC      drivers/mmc/core/sdio_cis.o
  CC      drivers/firmware/efi/libstub/gop.o
  CC      drivers/mmc/host/sdhci-pci-gli.o
  CC      drivers/mmc/core/sdio_io.o
  CC      drivers/firmware/efi/libstub/intrinsics.o
  CC      drivers/mmc/core/sdio_irq.o
  CC      drivers/firmware/efi/libstub/kaslr.o
  CC      drivers/mmc/host/dw_mmc.o
  CC      drivers/firmware/efi/libstub/lib-cmdline.o
  CC      drivers/mmc/core/sd_uhs2.o
  CC      drivers/firmware/efi/libstub/lib-ctype.o
  CC      drivers/firmware/efi/libstub/lib-fdt.o
  CC      drivers/firmware/efi/libstub/lib-fdt_empty_tree.o
  CC      drivers/firmware/efi/libstub/lib-fdt_ro.o
  CC      drivers/firmware/efi/libstub/lib-fdt_rw.o
  AR      drivers/crypto/zte/built-in.a
  AR      drivers/crypto/built-in.a
  CC      drivers/firmware/efi/efi.o
  CC      drivers/firmware/efi/libstub/lib-fdt_sw.o
  CC      drivers/mmc/core/slot-gpio.o
  CC      drivers/firmware/efi/libstub/lib-fdt_wip.o
  CC      drivers/firmware/efi/libstub/lib-ucs2_string.o
  CC      drivers/mmc/host/dw_mmc-pltfm.o
  CC      drivers/firmware/efi/libstub/mem.o
  CC      drivers/mmc/core/regulator.o
  AR      drivers/firmware/imx/built-in.a
  CC      drivers/clocksource/timer-of.o
  CC      drivers/firmware/efi/libstub/pci.o
  CC      drivers/mmc/host/sdhci-pltfm.o
  CC      drivers/clocksource/timer-probe.o
  CC      drivers/mmc/core/pwrseq.o
  CC      drivers/clocksource/mmio.o
  CC      drivers/firmware/efi/libstub/primary_display.o
  CC      drivers/mmc/host/sdhci-cadence-core.o
  CC      drivers/mmc/core/pwrseq_simple.o
  CC      drivers/clocksource/arm_arch_timer.o
  CC      drivers/firmware/efi/libstub/printk.o
  CC      drivers/mmc/core/pwrseq_emmc.o
  CC      drivers/mmc/host/sdhci-cadence-phy-v6.o
  CC      drivers/clocksource/arm_arch_timer_mmio.o
  CC      drivers/firmware/efi/libstub/random.o
  CC      drivers/mmc/core/block.o
  CC      drivers/mmc/host/cqhci-core.o
  CC      drivers/clocksource/timer-sp804.o
  CC      drivers/firmware/efi/libstub/randomalloc.o
  CC      drivers/clocksource/dummy_timer.o
  CC      drivers/firmware/efi/libstub/secureboot.o
  AR      drivers/mmc/host/built-in.a
  CC      drivers/firmware/efi/vars.o
  AR      drivers/clocksource/built-in.a
  CC      drivers/firmware/psci/psci.o
  CC      drivers/mmc/core/queue.o
  CC      drivers/firmware/efi/libstub/skip_spaces.o
  CC      drivers/firmware/efi/libstub/smbios.o
  CC      drivers/hid/usbhid/hid-core.o
  AR      drivers/firmware/psci/built-in.a
  CC      drivers/firmware/efi/libstub/string.o
  CC      drivers/of/base.o
  AR      drivers/mmc/core/built-in.a
  AR      drivers/mmc/built-in.a
  CC      drivers/hid/hid-core.o
  CC      drivers/firmware/efi/libstub/systable.o
  CC      drivers/firmware/efi/libstub/tpm.o
  AR      drivers/hid/usbhid/built-in.a
  CC      drivers/firmware/efi/reboot.o
  CC      drivers/of/cpu.o
  AR      drivers/firmware/qcom/built-in.a
  AR      drivers/platform/surface/built-in.a
  AR      drivers/platform/arm64/built-in.a
  AR      drivers/platform/built-in.a
  CC      drivers/firmware/efi/libstub/vsprintf.o
  CC      drivers/hid/hid-input.o
  CC      drivers/of/device.o
  CC      drivers/firmware/efi/memattr.o
  STUBCPY drivers/firmware/efi/libstub/alignedmem.stub.o
  STUBCPY drivers/firmware/efi/libstub/arm64-stub.stub.o
  STUBCPY drivers/firmware/efi/libstub/arm64.stub.o
  STUBCPY drivers/firmware/efi/libstub/bli.stub.o
  STUBCPY drivers/firmware/efi/libstub/efi-stub-entry.stub.o
  STUBCPY drivers/firmware/efi/libstub/efi-stub-helper.stub.o
  STUBCPY drivers/firmware/efi/libstub/efi-stub.stub.o
  STUBCPY drivers/firmware/efi/libstub/fdt.stub.o
  STUBCPY drivers/firmware/efi/libstub/file.stub.o
  STUBCPY drivers/firmware/efi/libstub/gop.stub.o
  STUBCPY drivers/firmware/efi/libstub/intrinsics.stub.o
  STUBCPY drivers/firmware/efi/libstub/kaslr.stub.o
  STUBCPY drivers/firmware/efi/libstub/lib-cmdline.stub.o
  STUBCPY drivers/firmware/efi/libstub/lib-ctype.stub.o
  STUBCPY drivers/firmware/efi/libstub/lib-fdt.stub.o
  STUBCPY drivers/firmware/efi/libstub/lib-fdt_empty_tree.stub.o
  STUBCPY drivers/firmware/efi/libstub/lib-fdt_ro.stub.o
  CC      drivers/of/module.o
  CC      drivers/mailbox/mailbox.o
  STUBCPY drivers/firmware/efi/libstub/lib-fdt_rw.stub.o
  STUBCPY drivers/firmware/efi/libstub/lib-fdt_sw.stub.o
  STUBCPY drivers/firmware/efi/libstub/lib-fdt_wip.stub.o
  STUBCPY drivers/firmware/efi/libstub/lib-ucs2_string.stub.o
  STUBCPY drivers/firmware/efi/libstub/mem.stub.o
  STUBCPY drivers/firmware/efi/libstub/pci.stub.o
  STUBCPY drivers/firmware/efi/libstub/primary_display.stub.o
  STUBCPY drivers/firmware/efi/libstub/printk.stub.o
  STUBCPY drivers/firmware/efi/libstub/random.stub.o
  STUBCPY drivers/firmware/efi/libstub/randomalloc.stub.o
  STUBCPY drivers/firmware/efi/libstub/secureboot.stub.o
  STUBCPY drivers/firmware/efi/libstub/skip_spaces.stub.o
  STUBCPY drivers/firmware/efi/libstub/smbios.stub.o
  STUBCPY drivers/firmware/efi/libstub/string.stub.o
  STUBCPY drivers/firmware/efi/libstub/systable.stub.o
  STUBCPY drivers/firmware/efi/libstub/tpm.stub.o
  STUBCPY drivers/firmware/efi/libstub/vsprintf.stub.o
  AR      drivers/firmware/efi/libstub/lib.a
  CC      drivers/firmware/efi/tpm.o
  CC      drivers/of/platform.o
  CC      drivers/hid/hid-quirks.o
  AR      drivers/mailbox/built-in.a
  AR      drivers/firmware/samsung/built-in.a
  CC      drivers/hid/hid-generic.o
  CC      drivers/firmware/efi/memmap.o
  CC      drivers/of/property.o
  AR      drivers/virt/vboxguest/built-in.a
  AR      drivers/virt/coco/built-in.a
  AR      drivers/virt/built-in.a
  AR      drivers/hid/built-in.a
  CC      drivers/extcon/extcon.o
  CC      drivers/firmware/smccc/bus.o
  CC      drivers/firmware/efi/fdtparams.o
  CC      drivers/firmware/smccc/smccc.o
  CC      drivers/firmware/efi/esrt.o
  CC      drivers/extcon/devres.o
  CC      drivers/firmware/smccc/kvm_guest.o
  CC      drivers/of/kobj.o
  AR      drivers/extcon/built-in.a
  AR      drivers/firmware/tegra/built-in.a
  CC      drivers/firmware/efi/runtime-wrappers.o
  CC      drivers/firmware/smccc/soc_id.o
  CC      drivers/of/fdt.o
  CC      drivers/perf/arm_pmu.o
  AR      drivers/firmware/smccc/built-in.a
  AR      drivers/ras/amd/atl/built-in.a
  CC      drivers/ras/ras.o
  CC      drivers/firmware/efi/efi-init.o
  DTC     drivers/of/empty_root.dtb
  CC      drivers/of/fdt_address.o
  CC      drivers/perf/arm_pmu_platform.o
  CC      drivers/firmware/efi/arm-runtime.o
  CC      drivers/of/address.o
  AR      drivers/ras/built-in.a
  AR      drivers/firmware/xilinx/built-in.a
  CC      drivers/perf/arm_pmuv3.o
  AR      drivers/hwtracing/intel_th/built-in.a
  CC      drivers/firmware/efi/earlycon.o
  CC      drivers/of/irq.o
  CC      drivers/firmware/arm_scpi.o
  AR      drivers/firmware/efi/built-in.a
  CC      drivers/perf/arm_brbe.o
  CC      drivers/of/of_reserved_mem.o
  AR      drivers/android/built-in.a
  CC      drivers/firmware/dmi_scan.o
  CC      drivers/of/of_numa.o
  CC      drivers/nvmem/layouts/fixed-layout.o
  AR      drivers/perf/built-in.a
  CC      drivers/firmware/dmi-id.o
  CC      drivers/of/kexec.o
  CC      drivers/nvmem/core.o
  AR      drivers/nvmem/layouts/built-in.a
  CC      drivers/interconnect/core.o
  AR      drivers/firmware/built-in.a
  CC      drivers/nvmem/layouts.o
  WRAP    drivers/of/empty_root.dtb.S
  AS      drivers/of/empty_root.dtb.o
  AR      drivers/of/built-in.a
  CC      drivers/interconnect/bulk.o
  AR      drivers/resctrl/built-in.a
  CC      drivers/interconnect/debugfs-client.o
  CC      drivers/nvmem/zx279133-efuse.o
  AR      drivers/interconnect/built-in.a
  AR      drivers/nvmem/built-in.a
  AR      drivers/built-in.a
  AR      built-in.a
  AR      built-in-fixup.a
  COPY    vmlinux.a
  LD      vmlinux.o
  MODPOST vmlinux.symvers
  CC      .vmlinux.export.o
  UPD     include/generated/utsversion.h
  CC      init/version-timestamp.o
  KSYMS   .tmp_vmlinux0.kallsyms.S
  AS      .tmp_vmlinux0.kallsyms.o
  LD      .tmp_vmlinux1
  KSYMS   .tmp_vmlinux1.kallsyms.S
  AS      .tmp_vmlinux1.kallsyms.o
  LD      .tmp_vmlinux2
  KSYMS   .tmp_vmlinux2.kallsyms.S
  AS      .tmp_vmlinux2.kallsyms.o
  LD      vmlinux.unstripped
  SYSMAP  System.map
  SORTTAB vmlinux.unstripped
  OBJCOPY vmlinux
  GEN     modules.builtin.modinfo
  GEN     modules.builtin
  OBJCOPY arch/arm64/boot/Image
make[1]: Leaving directory '/tmp/probe/build'
```
