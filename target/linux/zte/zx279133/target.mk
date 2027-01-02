ARCH := aarch64
CPU_TYPE := cortex-a53
LOADADDR := 0x80200000

# Linux 7.4 kernel-onutik + OpenONU ZTE 7.4 patch stack.  Only the subset that
# applies cleanly is accepted by prepare-kernel.sh.
KERNEL_PLATFORM := zte
KERNEL_DEFCONFIG := zx279133_ros_defconfig
KERNEL_RELEASE := 7.4.0
KERNEL_DTB_DIR := arch/arm64/boot/dts/zte
KERNEL_MAKE_TARGETS := Image
KERNEL_PREPARE_SCRIPT := $(CURDIR)/target/linux/zte/prepare-kernel.sh
KERNEL_ALL_BUILTIN :=
KERNEL_DTB_CHECK :=
KERNEL_DRIVER_SYMBOLS :=
KERNEL_BUILTINS := ETHERNET NET_VENDOR_ZTE ZTE_ZX279133_ETH \
	ZTE_ZX279133_DIRECT_GE ZTE_ZX279133_PON GPIOLIB OF_GPIO GPIO_ZX279133 \
	WATCHDOG ZX279133_WATCHDOG I2C_GPIO I2C_ALGOBIT LEDS_GPIO \
	PTP_1588_CLOCK PCS_XPCS MDIO_ZX279133

# SG350H is a RAM-only bring-up target.  The kernel embeds the ZTE NNP
# Ethernet, direct GE and PON drivers, but RouterOS PON userspace integration
# and the stock zxboot UBI layout are not implemented yet.
FIT_BOOTARGS := console=ttyAMA0,115200
UBI_NODE :=
RAMBOOT_UBI_READONLY :=
KERNEL_IMAGE_LIMIT := 0x1f80000
