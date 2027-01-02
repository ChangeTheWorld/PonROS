PPE_ARGS := ros_ppe=1 nf_conntrack.acct=1 mt7915e.wed_enable=1 mt7915e.npu_enable=1 ros_ppe_l2=1
FIT_BOOTARGS ?= $(PPE_ARGS)
KERNEL_IMAGE_LIMIT ?= 16777216
FIT_DIR := $(BUILD_DIR)/fit
UBI_NODE ?= /soc/nand-controller@1fa11000/nand@0/partitions/partition@20000
RAMBOOT_UBI_READONLY ?= 1

.PHONY: ramboot.itb sysupgrade.itb
ramboot.itb sysupgrade.itb: initramfs.cpio.xz kernel.bin
	mkdir -p "$(FIT_DIR)/$(@:%.itb=%)"
	cd "$(FIT_DIR)/$(@:%.itb=%)" && { \
		xz --format=lzma -6 -c "$(PRODUCT)-kernel.bin" > Image.lzma; \
		cp "$(DTB)" board.dtb; \
		args=$$(fdtget board.dtb /chosen bootargs 2>/dev/null || true); \
		fdtput -t s board.dtb /chosen bootargs "$$args ponros.persist=$(if $(filter sysupgrade.itb,$@),1,0) $(FIT_BOOTARGS)"; \
		if [[ "$@" == ramboot.itb && -n "$(RAMBOOT_UBI_READONLY)" ]]; then fdtput board.dtb "$(UBI_NODE)" read-only; fi; \
		if [[ "$(KERNEL_PLATFORM)" == airoha ]]; then python3 "$(CURDIR)/scripts/check_dtb.py" board.dtb --mode "$(@:%.itb=%)" --board "$(firstword $(DEVICE_SUPPORTED_DEVICES))"; fi; \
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
		python3 "$(CURDIR)/scripts/check_fit.py" . "$(PRODUCT)-kernel.bin" "$@" "$(KERNEL_IMAGE_LIMIT)"; \
		mkimage -l "$@"; \
		cp "$@" "$(PRODUCT)-$@"; \
	}
