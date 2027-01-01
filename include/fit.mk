FIT_DIR := $(BUILD_DIR)/fit
BOOTARGS_PROPERTIES ?= bootargs
FIT_INITRD := $(PRODUCT)-initramfs.cpio.xz
ramboot.itb: private FIT_PERSIST := 0
sysupgrade.itb: private FIT_PERSIST := 1

ifeq ($(SPLIT_UBI),1)
sysupgrade.itb: private FIT_INITRD := $(SPLIT_DIR)/initrd.cpio.xz

# OpenWrt nand.sh looks for an explicit sysupgrade-<board>/ directory.
.PHONY: sysupgrade.bin
sysupgrade.bin: sysupgrade.itb
	work=$$(mktemp -d "$(BUILD_DIR)/.tar.XXXXXX"); \
	trap 'rm -rf "$$work"' EXIT; \
	dir="$$work/sysupgrade-$(PROFILE)"; \
	mkdir "$$dir"; \
	printf 'BOARD=%s\n' '$(PROFILE)' > "$$dir/CONTROL"; \
	cp "$(PRODUCT)-sysupgrade.itb" "$$dir/kernel"; \
	cp "$(SPLIT_DIR)/root" "$$dir/root"; \
	tar -C "$$work" --sort=name --owner=0 --group=0 --numeric-owner -cf "$$work/$@" "sysupgrade-$(PROFILE)"; \
	python3 scripts/append_fwtool_meta.py "$$work/$@" --board "$(PROFILE)" \
		--supported-devices "$(DEVICE_SUPPORTED_DEVICES)" --compat-version 1.0 \
		--dist PonROS --version "$(ROS_VERSION)" --target "$(TARGET)"; \
	mv "$$work/$@" "$(PRODUCT)-$@"
endif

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
		cp "$(FIT_INITRD)" initrd.cpio.xz; \
		sed -e 's/@MODE@/$(@:%.itb=%)/g' -e 's/@PROFILE@/$(PROFILE)/g' -e 's/@LOADADDR@/$(KERNEL_LOADADDR)/g' \
			"$(CURDIR)/include/ramboot.its.in" > fit.its; \
		mkimage -f fit.its "$@"; \
		if [[ "$@" == sysupgrade.itb && "$(SPLIT_UBI)" != 1 ]]; then \
			python3 "$(CURDIR)/scripts/append_fwtool_meta.py" "$@" --board "$(PROFILE)" \
				--supported-devices "$(DEVICE_SUPPORTED_DEVICES)" --compat-version 1.1 \
				--compat-message "Install PonROS without keeping PonWrt settings (sysupgrade -n)." \
				--dist PonROS --version "$(ROS_VERSION)" --target "$(TARGET)"; \
		fi; \
		python3 "$(CURDIR)/scripts/check_fit.py" . "$(PRODUCT)-kernel.bin" "$@" --platform "$(SUBTARGET)"; \
		mkimage -l "$@"; \
		cp "$@" "$(PRODUCT)-$@"; \
	}
