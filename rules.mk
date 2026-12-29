SHELL := /bin/bash
.SHELLFLAGS := -eu -o pipefail -c
BUILD_ROOT ?= $(CURDIR)/build_dir
BIN_ROOT ?= $(CURDIR)/bin
DL_DIR := $(CURDIR)/dl
JOBS ?= $(shell nproc)
CROSS_COMPILE ?= $(if $(filter aarch64 arm64,$(shell uname -m)),,aarch64-linux-gnu-)
export PATH := $(PATH):/usr/sbin:/sbin
export CROSS_COMPILE
KERNEL_SRC ?= ../kernel-an758x-7.4
BUILD_DIR := $(abspath $(BUILD_ROOT))/$(TARGET)/$(PROFILE)
BIN_DIR := $(abspath $(BIN_ROOT))/targets/$(TARGET)
OUT := $(BUILD_DIR)/output
PREFIX := ponros-$(ROS_VERSION)-$(BOARD)-$(SUBTARGET)-$(PROFILE)
PRODUCT := $(OUT)/$(PREFIX)
LINUX := $(abspath $(KERNEL_SRC))
OBJ := $(BUILD_DIR)/obj-7.4
