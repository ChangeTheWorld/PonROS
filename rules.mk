SHELL := /bin/bash
.SHELLFLAGS := -eu -o pipefail -c
BUILD_ROOT ?= $(CURDIR)/build_dir
BIN_ROOT ?= $(CURDIR)/bin
DL_DIR := $(CURDIR)/dl
JOBS ?= $(shell nproc)
CROSS_COMPILE ?= $(if $(filter aarch64 arm64,$(shell uname -m)),,aarch64-linux-gnu-)
export PATH := $(PATH):/usr/sbin:/sbin
export CROSS_COMPILE
KERNEL_SRC ?= $(if $(wildcard ../kernel-onutik/arch/arm64/configs/qemu_ros_defconfig),../kernel-onutik)
BUILD_DIR := $(abspath $(BUILD_ROOT))/$(TARGET)/$(PROFILE)
BIN_DIR := $(abspath $(BIN_ROOT))/targets/$(TARGET)
OUT := $(BUILD_DIR)/output
PREFIX := onutik-$(ROS_VERSION)-$(BOARD)-$(SUBTARGET)-$(PROFILE)
PRODUCT := $(OUT)/$(PREFIX)
LINUX := $(if $(KERNEL_SRC),$(abspath $(KERNEL_SRC)),$(BUILD_DIR)/linux)
OBJ := $(BUILD_DIR)/obj
