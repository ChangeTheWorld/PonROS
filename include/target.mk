# Collect the profiles of each image file before expanding the selected device.
define RegisterSubtarget
$(eval SUBTARGET := $(1))
$(eval TARGET_DEVICES :=)
$(eval include $(BOARD_DIR)/image/Makefile)
$(eval profiles.$(BOARD)/$(1) := $(TARGET_DEVICES))
$(eval targets += $(BOARD)/$(1))
endef

define RegisterBoard
$(eval include $(1))
$(eval BOARD_DIR := target/linux/$(BOARD))
$(foreach sub,$(SUBTARGETS),$(call RegisterSubtarget,$(sub)))
endef

targets :=
$(strip $(foreach file,$(wildcard target/linux/*/Makefile),$(call RegisterBoard,$(file))))
.PHONY: list-devices
list-devices:
	@$(foreach t,$(targets),printf '%-18s %s\n' '$(t)' '$(or $(profiles.$(t)),(reserved))';)

ifneq ($(filter-out prereq list-devices clean dirclean,$(or $(MAKECMDGOALS),all)),)
ifneq ($(CONFIG),)
include $(CONFIG)
endif
ifneq ($(filter test-qemu,$(MAKECMDGOALS)),)
override PROFILE := qemu_virt
override TARGET := armsr/generic
endif
ifeq ($(TARGET),airoha)
override TARGET := airoha/an7581
endif
ifneq ($(DEVICE),)
PROFILE ?= $(DEVICE)
endif
ifeq ($(origin PROFILE),undefined)
PROFILE := $(if $(TARGET),$(firstword $(profiles.$(TARGET))),fiberhome_hg5585f-ct)
endif
TARGET ?= $(strip $(foreach t,$(targets),$(if $(filter $(PROFILE),$(profiles.$(t))),$(t))))
ifneq ($(words $(TARGET) $(PROFILE)),2)
$(error Select one TARGET and PROFILE)
endif
ifneq ($(filter $(profiles.$(TARGET)),$(PROFILE)),$(PROFILE))
$(error Unknown target/profile combination. Run make list-devices)
endif
BOARD_DIR := target/linux/$(firstword $(subst /, ,$(TARGET)))
# Discard the platform default from profile enumeration before selecting the board.
PON_DIR :=
WEBUI_DIR :=
SUBTARGET := $(lastword $(subst /, ,$(TARGET)))
include $(BOARD_DIR)/Makefile
include $(BOARD_DIR)/$(SUBTARGET)/target.mk
$(eval $(Device/$(PROFILE)))
ROS_IDENTITY ?= $(DEVICE_MODEL)$(if $(DEVICE_VARIANT),-$(DEVICE_VARIANT))
endif
