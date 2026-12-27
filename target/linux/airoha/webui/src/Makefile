OUT ?= .
WEBUI_CC ?= $(if $(CROSS_COMPILE),$(CROSS_COMPILE)gcc,$(shell command -v musl-gcc || echo gcc))
sources := npu-webui-d.c telemetry.c flows.c rest.c

$(OUT)/npu-webui-d: $(sources) webui.h Makefile
	$(WEBUI_CC) $(CFLAGS) -Os -Wall -Wextra -static -pthread -s -o $@ $(sources)
