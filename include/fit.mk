FIT_DIR := $(BUILD_DIR)/fit
BOOTARGS_PROPERTIES ?= bootargs
ramboot.itb: private FIT_PERSIST := 0
sysupgrade.itb: private FIT_PERSIST := 1

.PHONY: ramboot.itb sysupgrade.itb
ramboot.itb sysupgrade.itb: initramfs.cpio.xz kernel.bin
	mkdir -p "$(FIT_DIR)/$(@:%.itb=%)"
	cd "$(FIT_DIR)/$(@:%.itb=%)" && { \
		xz --format=lzma -6 -c "$(PRODUCT)-kernel.bin" > Image.lzma; \
		cp "$(DTB)" board.dtb; \
		args="$$(fdtget board.dtb /chosen bootargs) $(strip ponros.persist=$(FIT_PERSIST) $(FIT_BOOTARGS))"; \
		for property in $(BOOTARGS_PROPERTIES); do fdtput -t s board.dtb /chosen "$$property" "$$args"; done; \
		if [[ "$@" == ramboot.itb ]]; then \
			for node in $(RAMBOOT_RO_NODES); do fdtput board.dtb "$$node" read-only; done; \
		fi; \
		python3 "$(CURDIR)/scripts/check_dtb.py" board.dtb --mode "$(@:%.itb=%)" --board "$(firstword $(DEVICE_SUPPORTED_DEVICES))"; \
		cp "$(PRODUCT)-initramfs.cpio.xz" initrd.cpio.xz; \
		sed -e 's/@MODE@/$(@:%.itb=%)/g' -e 's/@PROFILE@/$(PROFILE)/g' -e 's/@LOADADDR@/$(KERNEL_LOADADDR)/g' \
			"$(CURDIR)/include/ramboot.its.in" > fit.its; \
		mkimage -f fit.its "$@"; \
		if [[ "$@" == sysupgrade.itb ]]; then \
			python3 "$(CURDIR)/scripts/append_fwtool_meta.py" "$@" --board "$(PROFILE)" \
				--supported-devices "$(DEVICE_SUPPORTED_DEVICES)" --compat-version 1.1 \
				--compat-message "Install PonROS without keeping PonWrt settings (sysupgrade -n)." \
				--dist PonROS --version "$(ROS_VERSION)" --target "$(TARGET)"; \
		fi; \
		python3 "$(CURDIR)/scripts/check_fit.py" . "$(PRODUCT)-kernel.bin" "$@" --platform "$(SUBTARGET)"; \
		mkimage -l "$@"; \
		cp "$@" "$(PRODUCT)-$@"; \
	}
