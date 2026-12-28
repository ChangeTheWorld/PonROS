define Device/an7581-4port
  KERNEL_LOADADDR := $(LOADADDR)
  ROS_DISK_MB := 96
  ROS_EXTRA_PACKAGES := option
  WIFI_DIR := $(BOARD_DIR)/an7581/wifi
  ROS_DEFCONF := $(BOARD_DIR)/an7581/defconf/an7581-4port.rsc
  IMAGES := ramboot.itb sysupgrade.itb
endef

define Device/fiberhome_hg5585f-ct
  $(Device/an7581-4port)
  DEVICE_VENDOR := FiberHome
  DEVICE_MODEL := HG5585F
  DEVICE_VARIANT := CT
  DEVICE_DTS := an7581-fiberhome-hg5585f-ct
  DEVICE_SUPPORTED_DEVICES := fiberhome,hg5585f-ct fiberhome,hg5585f-ct-usb-sfp
endef
TARGET_DEVICES += fiberhome_hg5585f-ct

define Device/fiberhome_hg5585f-cu
  $(Device/an7581-4port)
  DEVICE_VENDOR := FiberHome
  DEVICE_MODEL := HG5585F
  DEVICE_VARIANT := CU
  DEVICE_DTS := an7581-fiberhome-hg5585f-cu
  DEVICE_SUPPORTED_DEVICES := fiberhome,hg5585f-cu fiberhome,hg5585f-cu-usb-sfp
endef
TARGET_DEVICES += fiberhome_hg5585f-cu

define Device/an7581-spinand
  $(Device/an7581-4port)
  DEVICE_CONFIG := $(BOARD_DIR)/an7581/config-spinand-en8811h
  UBI_NODE := /soc/spi@1fa10000/nand@0/partitions/partition@20000
endef

define Device/znxt_zn515xg-d
  $(Device/an7581-spinand)
  DEVICE_VENDOR := ZNXT
  DEVICE_MODEL := ZN515XG-D
  DEVICE_DTS := an7581-znxt-zn515xg-d
  DEVICE_SUPPORTED_DEVICES := znxt,zn515xg-d
  WIFI_EXTRA_FIRMWARE := mediatek/mt7916_eeprom.bin
endef
TARGET_DEVICES += znxt_zn515xg-d

define Device/h3c_hm2004-du
  $(Device/an7581-spinand)
  DEVICE_VENDOR := H3C
  DEVICE_MODEL := HM2004-DU
  DEVICE_DTS := an7581-h3c-hm2004-du
  DEVICE_SUPPORTED_DEVICES := h3c,hm2004-du
endef
TARGET_DEVICES += h3c_hm2004-du
