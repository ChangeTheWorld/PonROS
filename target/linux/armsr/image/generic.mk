define Device/qemu_virt
  DEVICE_VENDOR := QEMU
  DEVICE_MODEL := virt
  ROS_DISK_MB := 128
  ROS_EXTRA_PACKAGES := option
  IMAGES := kernel.bin initramfs.cpio.xz
endef
TARGET_DEVICES += qemu_virt
