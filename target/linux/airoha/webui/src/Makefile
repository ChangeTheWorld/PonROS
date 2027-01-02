OUT ?= .
WEBUI_CC ?= $(if $(CROSS_COMPILE),$(CROSS_COMPILE)gcc,$(shell command -v musl-gcc || echo gcc))
# Native musl-gcc needs the host Linux UAPI headers after its own libc headers.
ifeq ($(notdir $(WEBUI_CC)),musl-gcc)
UAPI := -idirafter /usr/include/$(shell gcc -dumpmachine) -idirafter /usr/include
endif
sources := npu-webui-d.c telemetry.c flows.c rest.c pon.c cJSON.c
common := firmware.c firmware.h firmware_hash.h webui.h Makefile

.PHONY: all
all: $(OUT)/npu-webui-d $(OUT)/onutik-sysupgrade

# Existing flow accounting uses GNU typeof.
$(OUT)/npu-webui-d: CFLAGS += -DCJSON_NESTING_LIMIT=32
$(OUT)/npu-webui-d: STANDARD := gnu99
$(OUT)/onutik-sysupgrade: STANDARD := c99
$(OUT)/npu-webui-d: $(sources) $(common) pon.h cJSON.h
$(OUT)/onutik-sysupgrade: sysupgrade_cli.c $(common)

$(OUT)/npu-webui-d $(OUT)/onutik-sysupgrade:
	$(WEBUI_CC) $(CFLAGS) $(UAPI) -std=$(STANDARD) -Os -Wall -Wextra -static -pthread -s -o $@ $(filter %.c,$^) -lm
