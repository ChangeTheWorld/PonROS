# Keep platform policy in the target files; the defaults preserve the AN7581
# build while allowing another SoC to supply its own kernel source and config.
KERNEL_ARCH ?= arm64
KERNEL_PLATFORM ?= $(if $(filter airoha,$(BOARD)),airoha,generic)
KERNEL_DEFCONFIG ?= qemu_ros_defconfig
KERNEL_CONFIG_TARGETS ?= $(if $(filter airoha,$(KERNEL_PLATFORM)),an7581_ros.config)
KERNEL_RELEASE ?= 7.4.0
KERNEL_IMAGE_REL ?= arch/$(KERNEL_ARCH)/boot/Image
KERNEL_MAKE_TARGETS ?= Image modules
KERNEL_DTB_DIR ?= arch/$(KERNEL_ARCH)/boot/dts/$(BOARD)
KERNEL_ALL_BUILTIN ?= $(if $(filter airoha,$(KERNEL_PLATFORM)),1)
KERNEL_DTB_CHECK ?= $(if $(filter airoha,$(KERNEL_PLATFORM)),1)
KERNEL_DRIVER_SYMBOLS ?= $(DRIVER_SYMBOLS)

DTB := $(OBJ)/$(KERNEL_DTB_DIR)/$(DEVICE_DTS).dtb
KERNEL := $(OBJ)/$(KERNEL_IMAGE_REL)
KMAKE = $(MAKE) -C "$(LINUX)" O="$(OBJ)" ARCH=$(KERNEL_ARCH) LOCALVERSION= CROSS_COMPILE=$(CROSS_COMPILE)
BUILTINS := ROUTEROS_COMPAT PPP PPPOE WIREGUARD $(KERNEL_BUILTINS)
ifeq ($(KERNEL_PLATFORM),airoha)
BUILTINS += $(AN7581_BUILTINS) NET_AIROHA NET_AIROHA_NPU NET_AIROHA_SOC_WED NET_AIROHA_FLOW_STATS \
            ROS_FLOW_OFFLOAD MT7915E AIROHA_XPON AIROHA_EN7572 AIROHA_PAGED_BOSA \
            MTD_UBI MTD_UBI_NVMEM UBIFS_FS MTD_SPI_NAND MTD_NAND_MTK
endif

.PHONY: prepare kernel
prepare: prereq
ifeq ($(KERNEL_SRC),)
	mkdir -p "$(LINUX)"
	git init -q "$(LINUX)"
	git -C "$(LINUX)" cat-file -e "$(KERNEL_GIT_REV)^{commit}" 2>/dev/null || \
		git -C "$(LINUX)" fetch --depth 1 "$(KERNEL_GIT_URL)" "$(KERNEL_GIT_REV)"
	git -C "$(LINUX)" checkout -q --detach "$(KERNEL_GIT_REV)"
endif
ifneq ($(strip $(KERNEL_PREPARE_SCRIPT)),)
	bash "$(KERNEL_PREPARE_SCRIPT)" "$(LINUX)" "$(DL_DIR)"
endif
	test -f "$(LINUX)/arch/$(KERNEL_ARCH)/configs/$(KERNEL_DEFCONFIG)"
	mkdir -p "$(OBJ)" "$(OUT)"
	$(KMAKE) $(KERNEL_DEFCONFIG)
ifneq ($(strip $(KERNEL_CONFIG_TARGETS)),)
	for config_target in $(KERNEL_CONFIG_TARGETS); do $(KMAKE) $$config_target; done
endif
ifeq ($(KERNEL_PLATFORM),airoha)
	grep -Fx 'CONFIG_BLK_DEV_RAM_SIZE=98304' "$(OBJ)/.config"
	grep -Fx '# CONFIG_CFG80211_REQUIRE_SIGNED_REGDB is not set' "$(OBJ)/.config"
endif
	for item in $(BUILTINS); do grep -Fx "CONFIG_$$item=y" "$(OBJ)/.config"; done

kernel: prepare
	$(KMAKE) -j$(JOBS) $(KERNEL_MAKE_TARGETS) $(if $(DEVICE_DTS),$(BOARD)/$(DEVICE_DTS).dtb)
	grep -Fx '$(KERNEL_RELEASE)' "$(OBJ)/include/config/kernel.release"
ifeq ($(KERNEL_ALL_BUILTIN),1)
	test -z "$$(grep '=m$$' "$(OBJ)/.config")"
	for module in nf_{conntrack,nat}_{ftp,tftp,irc,h323,sip,pptp}; do \
		grep -Fx "net/netfilter/ros/$$module.o" "$(OBJ)/net/netfilter/ros/modules.order"; \
	done
endif
ifneq ($(strip $(KERNEL_DRIVER_SYMBOLS)),)
	for symbol in $(KERNEL_DRIVER_SYMBOLS); do grep -Fw "$$symbol" "$(OBJ)/System.map"; done
endif
ifeq ($(KERNEL_DTB_CHECK),1)
	python3 scripts/check_dtb.py "$(DTB)" --mode raw --board "$(firstword $(DEVICE_SUPPORTED_DEVICES))"
endif
