FIT_DIR := $(BUILD_DIR)/fit

.PHONY: ramboot.itb
ramboot.itb: initramfs.cpio.xz kernel.bin
	mkdir -p "$(FIT_DIR)"
	xz --format=lzma -6 -c "$(PRODUCT)-kernel.bin" > "$(FIT_DIR)/Image.lzma"
	cp "$(DTB)" "$(FIT_DIR)/board.dtb"
	cp "$(PRODUCT)-initramfs.cpio.xz" "$(FIT_DIR)/initrd.cpio.xz"
	sed -e 's/@PROFILE@/$(PROFILE)/g' -e 's/@LOADADDR@/$(KERNEL_LOADADDR)/g' \
		include/ramboot.its.in > "$(FIT_DIR)/fit.its"
	cd "$(FIT_DIR)" && mkimage -f fit.its ramboot.itb
	mkimage -l "$(FIT_DIR)/ramboot.itb"
	python3 scripts/check_fit.py "$(FIT_DIR)" "$(PRODUCT)-kernel.bin"
	cp "$(FIT_DIR)/ramboot.itb" "$(PRODUCT)-$@"
