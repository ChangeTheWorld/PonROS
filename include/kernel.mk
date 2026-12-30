DTB := $(OBJ)/arch/arm64/boot/dts/$(BOARD)/$(DEVICE_DTS).dtb
KERNEL := $(OBJ)/arch/arm64/boot/Image
KMAKE = $(MAKE) -C "$(LINUX)" O="$(OBJ)" ARCH=arm64 LOCALVERSION= CROSS_COMPILE=$(CROSS_COMPILE)
BUILTINS := ROUTEROS_COMPAT PPP PPPOE WIREGUARD
ifneq ($(DEVICE_DTS),)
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
	test -f "$(LINUX)/arch/arm64/configs/qemu_ros_defconfig"
	mkdir -p "$(OBJ)" "$(OUT)"
	$(KMAKE) qemu_ros_defconfig
ifneq ($(DEVICE_DTS),)
	$(KMAKE) an7581_ros.config
	grep -Fx 'CONFIG_BLK_DEV_RAM_SIZE=98304' "$(OBJ)/.config"
	grep -Fx '# CONFIG_CFG80211_REQUIRE_SIGNED_REGDB is not set' "$(OBJ)/.config"
endif
	for item in $(BUILTINS); do grep -Fx "CONFIG_$$item=y" "$(OBJ)/.config"; done

kernel: prepare
	$(KMAKE) -j$(JOBS) Image modules $(if $(DEVICE_DTS),$(BOARD)/$(DEVICE_DTS).dtb)
	grep -Fx '7.4.0' "$(OBJ)/include/config/kernel.release"
ifneq ($(DEVICE_DTS),)
	test -z "$$(grep '=m$$' "$(OBJ)/.config")"
	for module in nf_{conntrack,nat}_{ftp,tftp,irc,h323,sip,pptp}; do \
		grep -Fx "net/netfilter/ros/$$module.o" "$(OBJ)/net/netfilter/ros/modules.order"; \
	done
	for symbol in $(DRIVER_SYMBOLS); do grep -Fw "$$symbol" "$(OBJ)/System.map"; done
	python3 scripts/check_dtb.py "$(DTB)" --mode raw --board "$(firstword $(DEVICE_SUPPORTED_DEVICES))"
endif
