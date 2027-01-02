ARCH := aarch64
CPU_TYPE := cortex-a53
LOADADDR := 0x80200000

# Linux 7.4 kernel-onutik + OpenONU ZTE 7.4 patch stack.  Only the subset that
# applies cleanly is accepted by prepare-kernel.sh.
KERNEL_PLATFORM := zte
KERNEL_DEFCONFIG := zx279133_ros_defconfig
KERNEL_RELEASE := 7.4.0+
KERNEL_DTB_DIR := arch/arm64/boot/dts/zte
KERNEL_MAKE_TARGETS := Image
KERNEL_PREPARE_SCRIPT := $(CURDIR)/target/linux/zte/prepare-kernel.sh
KERNEL_ALL_BUILTIN :=
KERNEL_DTB_CHECK :=
KERNEL_DRIVER_SYMBOLS :=

# SG350H starts as a RAM-only bring-up target.  Routing through RouterOS is not
# enabled until the ZTE PON netdevice/userspace bridge exists, and the stock
# zxboot UBI layout is not made writable by the RAMBoot DTB.
FIT_BOOTARGS := console=ttyAMA0,115200
UBI_NODE :=
RAMBOOT_UBI_READONLY :=
KERNEL_IMAGE_LIMIT := 0x1f80000
