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
		--dist ONUTik --version "$(ROS_VERSION)" --target "$(TARGET)"; \
	mv "$$work/$@" "$(PRODUCT)-$@"
endif

.PHONY: ramboot.itb sysupgrade.itb
ramboot.itb sysupgrade.itb: initramfs.cpio.xz kernel.bin
	mkdir -p "$(FIT_DIR)/$(@:%.itb=%)"
	cd "$(FIT_DIR)/$(@:%.itb=%)" && { \
		case "$(KERNEL_FIT_COMPRESSION)" in \
			gzip) gzip -9 -c "$(PRODUCT)-kernel.bin" > Image.gz; \
				kernel_payload=Image.gz; kernel_compression=gzip ;; \
			none) cp "$(PRODUCT)-kernel.bin" Image; \
				kernel_payload=Image; kernel_compression=none ;; \
			*) xz --format=lzma -6 -c "$(PRODUCT)-kernel.bin" > Image.lzma; \
				kernel_payload=Image.lzma; kernel_compression=lzma ;; \
		esac; \
		cp "$(DTB)" board.dtb; \
		args="$$(fdtget board.dtb /chosen bootargs) $(strip onutik.persist=$(FIT_PERSIST) $(FIT_BOOTARGS))"; \
		for property in $(BOOTARGS_PROPERTIES); do fdtput -t s board.dtb /chosen "$$property" "$$args"; done; \
		if [[ "$@" == ramboot.itb ]]; then \
			for node in $(RAMBOOT_RO_NODES); do fdtput board.dtb "$$node" read-only; done; \
		fi; \
		python3 "$(CURDIR)/scripts/check_dtb.py" board.dtb --mode "$(@:%.itb=%)" --board "$(firstword $(DEVICE_SUPPORTED_DEVICES))"; \
		cp "$(FIT_INITRD)" initrd.cpio.xz; \
		sed -e 's/@MODE@/$(@:%.itb=%)/g' -e 's/@PROFILE@/$(PROFILE)/g' -e 's/@LOADADDR@/$(KERNEL_LOADADDR)/g' \
			-e "s/@KERNEL_PAYLOAD@/$$kernel_payload/g" -e "s/@KERNEL_COMPRESSION@/$$kernel_compression/g" \
			"$(CURDIR)/include/ramboot.its.in" > fit.its; \
		mkimage -f fit.its "$@"; \
		if [[ "$@" == sysupgrade.itb && "$(SPLIT_UBI)" != 1 ]]; then \
			python3 "$(CURDIR)/scripts/append_fwtool_meta.py" "$@" --board "$(PROFILE)" \
				--supported-devices "$(DEVICE_SUPPORTED_DEVICES)" --compat-version 1.1 \
				--compat-message "Install ONUTik without keeping PonWrt settings (sysupgrade -n)." \
				--dist ONUTik --version "$(ROS_VERSION)" --target "$(TARGET)"; \
		fi; \
		python3 "$(CURDIR)/scripts/check_fit.py" . "$(PRODUCT)-kernel.bin" "$@" --platform "$(SUBTARGET)" \
			--compression "$(KERNEL_FIT_COMPRESSION)"; \
		mkimage -l "$@"; \
		cp "$@" "$(PRODUCT)-$@"; \
	}
