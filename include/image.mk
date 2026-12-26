FLASH_MODULE := $(BUILD_DIR)/flash-uefi.ko
.PHONY: all audit kernel.bin initramfs.cpio.xz test-qemu
all: audit $(IMAGES)
	mkdir -p "$(BIN_DIR)"
	( flock 9; \
	  cp "$(PRODUCT)-abi.log" $(addprefix $(PRODUCT)-,$(sort kernel.bin initramfs.cpio.xz $(IMAGES))) "$(BIN_DIR)/"; \
	  cd "$(BIN_DIR)"; \
	  sha256sum ponros-* > sha256sums.tmp; \
	  mv sha256sums.tmp sha256sums; \
	) 9<"$(BIN_DIR)"

audit: kernel packages
	python3 scripts/check_ko_abi.py --symvers "$(OBJ)/Module.symvers" --npk "$(MAIN_NPK)" \
		--flash-out "$(FLASH_MODULE)" | tee "$(PRODUCT)-abi.log"

kernel.bin: audit
	cp "$(KERNEL)" "$(PRODUCT)-$@"

initramfs.cpio.xz: audit
	$(MAKE) -C stage1 OUT="$(BUILD_DIR)"
	scripts/mkramboot-disk.sh "$(PRODUCT)-$@" $(ROS_DISK_MB) "$(BUILD_DIR)/preinit" \
		"$(FLASH_MODULE)" "$(MAIN_NPK)" $(EXTRA_NPKS)

# A board may define Build/sysupgrade after adding persistent storage support.
.PHONY: sysupgrade.itb
sysupgrade.itb: kernel.bin initramfs.cpio.xz
	$(if $(Build/sysupgrade),$(Build/sysupgrade),$(error Missing Build/sysupgrade for $(PROFILE)))

test-qemu: prereq all
	@for transport in pci mmio; do \
		python3 scripts/qemu_smoke.py --allow-trial-license --transport $$transport \
			--kernel "$(PRODUCT)-kernel.bin" --initrd "$(PRODUCT)-initramfs.cpio.xz" \
			--log "$(BUILD_DIR)/qemu-$$transport.log"; \
	done
