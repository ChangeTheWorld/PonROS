define Device/fiberhome_hg5585f-ct
  DEVICE_VENDOR := FiberHome
  DEVICE_MODEL := HG5585F
  DEVICE_VARIANT := CT
  DEVICE_DTS := an7581-fiberhome-hg5585f-ct
  KERNEL_LOADADDR := $(LOADADDR)
  ROS_DISK_MB := 96
  ROS_EXTRA_PACKAGES := option
  IMAGES := ramboot.itb
  # IMAGES += sysupgrade.itb
endef
TARGET_DEVICES += fiberhome_hg5585f-ct
