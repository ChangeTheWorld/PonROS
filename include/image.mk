.PHONY: all audit kernel.bin initramfs.cpio.xz test-qemu
all: audit $(IMAGES)
	mkdir -p "$(BIN_DIR)"
	( flock 9; \
	  cp "$(PRODUCT)-abi.log" $(addprefix $(PRODUCT)-,$(sort kernel.bin initramfs.cpio.xz $(IMAGES))) "$(BIN_DIR)/"; \
	  cd "$(BIN_DIR)"; \
	  sha256sum onutik-* > sha256sums.tmp; \
	  mv sha256sums.tmp sha256sums; \
	) 9<"$(BIN_DIR)"

audit: kernel packages
	{ \
		cat "$(OBJ)/include/config/kernel.release"; \
		for item in $(BUILTINS); do grep -Fx "CONFIG_$$item=y" "$(OBJ)/.config"; done; \
	} > "$(PRODUCT)-abi.log"

kernel.bin: audit
	cp "$(KERNEL)" "$(PRODUCT)-$@"

AUTORUN_SCR := $(BUILD_DIR)/autorun.scr
ifeq ($(SPLIT_UBI),1)
SPLIT_DIR := $(BUILD_DIR)/split
endif
ifneq ($(WIFI_DIR),)
WIFI_CACHE ?= $(DL_DIR)/wifi-$(ROS_VERSION)
NPU_FIRMWARE_DIR ?= $(WIFI_DIR)/firmware/airoha
WIFI_NPK_DIR ?= $(ROS_NPK_DIR)
.PHONY: wifi
wifi: audit
	PYTHONPATH=scripts python3 "$(WIFI_DIR)/package.py" "$(BUILD_DIR)" "$(WIFI_CACHE)" "$(WIFI_NPK_DIR)" "$(NPU_FIRMWARE_DIR)" $(WIFI_EXTRA_FIRMWARE)

initramfs.cpio.xz: wifi
initramfs.cpio.xz: export WIFI_PAYLOAD := $(BUILD_DIR)/wifi
endif
ifneq ($(PON_DIR),)
.PHONY: pon
pon: audit
	bash "$(PON_DIR)/build.sh" "$(BUILD_DIR)"

initramfs.cpio.xz: pon
initramfs.cpio.xz: export PON_PAYLOAD := $(BUILD_DIR)/pon
endif

ifneq ($(WEBUI_DIR),)
.PHONY: webui
webui:
	mkdir -p "$(BUILD_DIR)/webui/assets"
	$(MAKE) -C "$(WEBUI_DIR)/src" OUT="$(BUILD_DIR)/webui"
	install -m 0644 "$(WEBUI_DIR)"/assets/{npu-cockpit.js,npu-cockpit.css,npu.html,pon.html,firmware.html} "$(BUILD_DIR)/webui/assets/"
	install -m 0755 "$(WEBUI_DIR)/start.sh" "$(BUILD_DIR)/webui/"

initramfs.cpio.xz: webui
initramfs.cpio.xz: export WEBUI_PAYLOAD := $(BUILD_DIR)/webui
endif

ifneq ($(filter %/config-spinand-en8811h,$(DEVICE_CONFIG)),)
.PHONY: en8811h-firmware
en8811h-firmware:
	bash "$(BOARD_DIR)/an7581/en8811h.sh" "$(DL_DIR)" "$(BUILD_DIR)"

initramfs.cpio.xz: en8811h-firmware
initramfs.cpio.xz: export EN8811H_FIRMWARE_PAYLOAD := $(BUILD_DIR)/en8811h
endif

ONUTIK_BUILD_TAG ?= $(shell git rev-parse --short HEAD 2>/dev/null || echo dev)
ROS_WIFI_DEFCONF ?= $(if $(WIFI_DIR),ros/files/defconf-wifi.rsc)
export ONUTIK_BUILD_TAG PROFILE TARGET ROS_VERSION
initramfs.cpio.xz: export ROS_SERVICE_DIR := $(OBJ)/net/netfilter/ros
initramfs.cpio.xz: audit $(ROS_DEFCONF) $(ROS_WIFI_DEFCONF)
	$(MAKE) -C stage1 OUT="$(BUILD_DIR)"
	{ \
		$(if $(ROS_IDENTITY),printf '/system identity set name="%s"\n' "$(ROS_IDENTITY)";) \
		$(if $(ROS_DEFCONF),cat "$(ROS_DEFCONF)";) \
		$(if $(ROS_WIFI_DEFCONF),cat "$(ROS_WIFI_DEFCONF)";) \
	} > "$(AUTORUN_SCR)"
	scripts/mkramboot-disk.sh $(if $(or $(ROS_IDENTITY),$(ROS_DEFCONF),$(ROS_WIFI_DEFCONF)),--autorun "$(AUTORUN_SCR)") \
		$(if $(SPLIT_DIR),--split-ubi "$(SPLIT_DIR)") \
		"$(PRODUCT)-$@" $(ROS_DISK_MB) "$(BUILD_DIR)/preinit" \
		"" "$(MAIN_NPK)" $(EXTRA_NPKS)

test-qemu: prereq all
	@for transport in pci mmio; do \
		python3 scripts/qemu_smoke.py --allow-trial-license --transport $$transport \
			--kernel "$(PRODUCT)-kernel.bin" --initrd "$(PRODUCT)-initramfs.cpio.xz" \
			--log "$(BUILD_DIR)/qemu-$$transport.log"; \
	done
