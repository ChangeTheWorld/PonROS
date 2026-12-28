FRAGMENTS := target/linux/generic/config-5.6-ros $(BOARD_DIR)/config-5.6 \
             $(wildcard $(BOARD_DIR)/$(SUBTARGET)/config-5.6) $(DEVICE_CONFIG)
DTS_DIR := $(LINUX)/arch/arm64/boot/dts/$(BOARD)
DTB := $(OBJ)/arch/arm64/boot/dts/$(BOARD)/$(DEVICE_DTS).dtb
KERNEL := $(OBJ)/arch/arm64/boot/Image

ifneq ($(filter %/config-spinand-en8811h,$(DEVICE_CONFIG)),)
FRAGMENTS += $(BUILD_DIR)/firmware.config
prepare: en8811h-firmware
.PHONY: en8811h-firmware
en8811h-firmware:
	bash $(BOARD_DIR)/an7581/en8811h.sh "$(DL_DIR)" "$(BUILD_DIR)"
endif

.PHONY: prepare kernel
prepare: prereq
	mkdir -p "$(LINUX)" "$(OBJ)" "$(OUT)"
ifneq ($(KERNEL_SRC),)
	test -f "$(KERNEL_SRC)/Kconfig"
	rsync -a --no-times --checksum --delete --exclude=.git "$(KERNEL_SRC)/" "$(LINUX)/"
else
	git init -q "$(BUILD_DIR)/source"
	git -C "$(BUILD_DIR)/source" cat-file -e "$(KERNEL_GIT_REV)^{commit}" 2>/dev/null || \
		git -C "$(BUILD_DIR)/source" fetch --depth 1 "$(KERNEL_GIT_URL)" "$(KERNEL_GIT_REV)"
	git -C "$(BUILD_DIR)/source" checkout -q --detach "$(KERNEL_GIT_REV)"
	rsync -a --no-times --checksum --delete --exclude=.git "$(BUILD_DIR)/source/" "$(LINUX)/"
endif
	for p in $(sort $(wildcard $(BOARD_DIR)/patches-5.6/*.patch)); do patch -d "$(LINUX)" -p1 < "$$p"; done
ifneq ($(DEVICE_DTS),)
	mkdir -p "$(DTS_DIR)"
	rsync -a --no-times --checksum $(BOARD_DIR)/dts/*.dts* "$(DTS_DIR)/"
endif
	scripts/kconfig-merge.sh "$(LINUX)" "$(OBJ)" $(FRAGMENTS)

kernel: prepare
	$(MAKE) -C "$(LINUX)" O="$(OBJ)" ARCH=arm64 CROSS_COMPILE=$(CROSS_COMPILE) -j$(JOBS) Image modules $(if $(DEVICE_DTS),$(BOARD)/$(DEVICE_DTS).dtb)
	test -s "$(OBJ)/kernel/ros_abi_compat.o"
	grep -Fx '5.6.3' "$(OBJ)/include/config/kernel.release"
ifneq ($(DRIVER_SYMBOLS),)
	for symbol in $(DRIVER_SYMBOLS); do grep -Fw "$$symbol" "$(OBJ)/System.map"; done
endif
ifneq ($(DEVICE_DTS),)
	python3 scripts/check_dtb.py "$(DTB)" --mode raw --board "$(firstword $(DEVICE_SUPPORTED_DEVICES))"
endif
