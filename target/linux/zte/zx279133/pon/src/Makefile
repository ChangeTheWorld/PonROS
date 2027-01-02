# SPDX-License-Identifier: GPL-2.0-only
OUT ?= .
CC ?= aarch64-linux-gnu-gcc
CFLAGS ?= -O2
CPPFLAGS += -I$(CURDIR) -I$(KERNEL_SRC)/include -I$(KERNEL_SRC)/include/uapi -I$(KERNEL_SRC)/arch/arm64/include/uapi
CFLAGS += -std=gnu11 -DZTE_CORE_PON_STANDALONE -D_GNU_SOURCE -Wall -Wextra -Wno-cpp -ffunction-sections -fdata-sections
LDFLAGS ?= -static -Wl,--gc-sections
POND_OBJS := uci_cfg.o omci_mib.o omci_flow.o epon_oam.o main.o
PONCTL_OBJS := uci_cfg.o ponctl.o
PONCAL_OBJS := uci_cfg.o pon_calibrate.o pon_calib_bin.o zte_core_common.o
all: $(OUT)/zte-pond $(OUT)/zte-ponctl $(OUT)/zte-pon-calibrate
$(OUT):
	mkdir -p $@
$(OUT)/zte-pond: $(POND_OBJS) | $(OUT)
	$(CC) $(LDFLAGS) -o $@ $(POND_OBJS) -lm
$(OUT)/zte-ponctl: $(PONCTL_OBJS) | $(OUT)
	$(CC) $(LDFLAGS) -o $@ $(PONCTL_OBJS) -lm
$(OUT)/zte-pon-calibrate: $(PONCAL_OBJS) | $(OUT)
	$(CC) $(LDFLAGS) -o $@ $(PONCAL_OBJS) -lm
%.o: %.c zte_pond.h
	$(CC) $(CFLAGS) $(CPPFLAGS) -c -o $@ $<
clean:
	rm -f *.o $(OUT)/zte-pond $(OUT)/zte-ponctl $(OUT)/zte-pon-calibrate
.PHONY: all clean
