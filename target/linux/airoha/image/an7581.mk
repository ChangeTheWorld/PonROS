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
