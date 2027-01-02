define Device/zte_g7715v5
  DEVICE_VENDOR := ZTE
  DEVICE_MODEL := ZXHN G7715V5
  DEVICE_DTS := zx279133-zte-g7715v5
  DEVICE_SUPPORTED_DEVICES := zte,g7715v5 zte,zxhn-g7715v5 zte,zx279133-g7715v5
  KERNEL_LOADADDR := $(LOADADDR)
  ROS_IDENTITY := G7715V5
  ROS_DISK_MB := 96
  ROS_EXTRA_PACKAGES := option
  WIFI_DIR := $(BOARD_DIR)/zx279133/wifi
  PON_DIR := $(BOARD_DIR)/zx279133/pon
  WEBUI_DIR := $(BOARD_DIR)/../airoha/webui
  ROS_DEFCONF := $(BOARD_DIR)/defconf/zx279133-4port.rsc
  RAMBOOT_RO_NODES := /soc/spi@10d0f000/flash@0/partitions/partition@1700000 \
                      /soc/spi@10d0f000/flash@0/partitions/partition@2700000
  SPLIT_UBI := 1
  IMAGES := ramboot.itb sysupgrade.bin
endef
TARGET_DEVICES += zte_g7715v5

# RAMBoot bring-up profile: no flash persistence yet, so only the
# ramboot.itb image is produced.
define Device/star_sg350h
  DEVICE_VENDOR := STAR
  DEVICE_MODEL := SG350H
  DEVICE_DTS := zx279133-star-sg350h
  DEVICE_SUPPORTED_DEVICES := star,sg350h zte,sg351-sg350-v1.1 zte,zx279133
  KERNEL_LOADADDR := $(LOADADDR)
  ROS_IDENTITY := SG350H
  ROS_DISK_MB := 96
  ROS_EXTRA_PACKAGES := option
  KERNEL_PATCHES := target/linux/zte/patches/0001-arm64-dts-zte-add-STAR-SG350H-board.patch
  KERNEL_CONFIG_FRAGMENTS := $(BOARD_DIR)/$(SUBTARGET)/star_sg350h.config
  # OEM zxboot U-Boot only ships a gzip decompressor (compression type 0).
  KERNEL_FIT_COMPRESSION := gzip
  PON_DIR := $(BOARD_DIR)/zx279133/pon
  WEBUI_DIR := $(BOARD_DIR)/../airoha/webui
  ROS_DEFCONF := $(BOARD_DIR)/defconf/zx279133-4port.rsc
  IMAGES := ramboot.itb
endef
TARGET_DEVICES += star_sg350h
