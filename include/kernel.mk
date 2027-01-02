DTB := $(OBJ)/arch/arm64/boot/dts/$(BOARD)/$(DEVICE_DTS).dtb
KERNEL := $(OBJ)/arch/arm64/boot/Image
KMAKE = $(MAKE) -C "$(LINUX)" O="$(OBJ)" ARCH=arm64 LOCALVERSION= CROSS_COMPILE=$(CROSS_COMPILE)
BUILTINS := ROUTEROS_COMPAT PPP PPPOE WIREGUARD $(PLATFORM_BUILTINS)

.PHONY: prepare kernel
prepare: prereq
ifeq ($(KERNEL_SRC),)
	mkdir -p "$(LINUX)"
	git init -q "$(LINUX)"
	git -C "$(LINUX)" cat-file -e "$(KERNEL_GIT_REV)^{commit}" 2>/dev/null || \
		git -C "$(LINUX)" fetch --depth 1 "$(KERNEL_GIT_URL)" "$(KERNEL_GIT_REV)"
	git -C "$(LINUX)" checkout -q --detach "$(KERNEL_GIT_REV)"
endif
	for patch in $(KERNEL_PATCHES); do patch -d "$(LINUX)" -p1 < "$$patch"; done
	test -f "$(LINUX)/arch/arm64/configs/qemu_ros_defconfig"
	mkdir -p "$(OBJ)" "$(OUT)"
	+$(KMAKE) qemu_ros_defconfig
ifneq ($(DEVICE_DTS),)
	+$(KMAKE) $(SUBTARGET)_ros.config
	for fragment in $(KERNEL_CONFIG_FRAGMENTS); do cat "$$fragment" >> "$(OBJ)/.config"; done
	+$(KMAKE) olddefconfig
	grep -Fx "CONFIG_BLK_DEV_RAM_SIZE=$$(($(ROS_DISK_MB) * 1024))" "$(OBJ)/.config"
	grep -Fx 'CONFIG_EXTRA_FIRMWARE=""' "$(OBJ)/.config"
	for item in $(PLATFORM_DISABLED); do grep -Fx "# CONFIG_$$item is not set" "$(OBJ)/.config"; done
endif
	for item in $(BUILTINS); do grep -Fx "CONFIG_$$item=y" "$(OBJ)/.config"; done

kernel: prepare
	+$(KMAKE) Image modules $(if $(DEVICE_DTS),$(BOARD)/$(DEVICE_DTS).dtb)
	grep -Fx '7.4.0' "$(OBJ)/include/config/kernel.release"
ifneq ($(DEVICE_DTS),)
	if [[ "$(SUBTARGET)" == "zx279133" ]]; then \
		test -z "$$(grep '=m$$' "$(OBJ)/.config" | grep -Ev '^CONFIG_(ATH12K|QCOM_QMI_HELPERS)=m$$')"; \
		test -s "$(OBJ)/drivers/soc/qcom/qmi_helpers.ko"; \
		test -s "$(OBJ)/drivers/net/wireless/ath/ath12k/ath12k.ko"; \
		test -s "$(OBJ)/drivers/net/wireless/ath/ath12k/wifi7/ath12k_wifi7.ko"; \
	else \
		test -z "$$(grep '=m$$' "$(OBJ)/.config")"; \
	fi
	for module in nf_{conntrack,nat}_{ftp,tftp,irc,h323,sip,pptp}; do \
		grep -Fx "net/netfilter/ros/$$module.o" "$(OBJ)/net/netfilter/ros/modules.order"; \
	done
	for symbol in $(DRIVER_SYMBOLS); do grep -Fw "$$symbol" "$(OBJ)/System.map"; done
	python3 scripts/check_dtb.py "$(DTB)" --mode raw --board "$(firstword $(DEVICE_SUPPORTED_DEVICES))"
endif
