FIT_DIR := $(BUILD_DIR)/fit
UBI_NODE ?= /soc/nand-controller@1fa11000/nand@0/partitions/partition@20000

.PHONY: ramboot.itb sysupgrade.itb
ramboot.itb sysupgrade.itb: initramfs.cpio.xz kernel.bin
	mkdir -p "$(FIT_DIR)/$(@:%.itb=%)"
	cd "$(FIT_DIR)/$(@:%.itb=%)" && { \
		xz --format=lzma -6 -c "$(PRODUCT)-kernel.bin" > Image.lzma; \
		cp "$(DTB)" board.dtb; \
		args=$$(fdtget board.dtb /chosen bootargs); \
		fdtput -t s board.dtb /chosen bootargs "$$args ponros.persist=$(if $(filter sysupgrade.itb,$@),1,0)"; \
		if [[ "$@" == ramboot.itb ]]; then fdtput board.dtb "$(UBI_NODE)" read-only; fi; \
		python3 "$(CURDIR)/scripts/check_dtb.py" board.dtb --mode "$(@:%.itb=%)" --board "$(firstword $(DEVICE_SUPPORTED_DEVICES))"; \
		cp "$(PRODUCT)-initramfs.cpio.xz" initrd.cpio.xz; \
		sed -e 's/@PROFILE@/$(PROFILE)/g' -e 's/@LOADADDR@/$(KERNEL_LOADADDR)/g' \
			"$(CURDIR)/include/ramboot.its.in" > fit.its; \
		mkimage -f fit.its "$@"; \
		python3 "$(CURDIR)/scripts/check_fit.py" . "$(PRODUCT)-kernel.bin" "$@"; \
		if [[ "$@" == sysupgrade.itb ]]; then \
			python3 "$(CURDIR)/scripts/append_fwtool_meta.py" "$@" --board "$(PROFILE)" \
				--supported-devices "$(DEVICE_SUPPORTED_DEVICES)" --compat-version 1.1 \
				--compat-message "Install PonROS without keeping PonWrt settings (sysupgrade -n)." \
				--dist PonROS --version "$(ROS_VERSION)" --target "$(TARGET)"; \
		fi; \
		mkimage -l "$@"; \
		cp "$@" "$(PRODUCT)-$@"; \
	}
