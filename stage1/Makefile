OUT ?= .
CFLAGS := -O2 -Wall -Wextra -static -s
.PHONY: all
all:
	$(CROSS_COMPILE)gcc $(CFLAGS) -o "$(OUT)/preinit" preinit.c persist.c
	$(CROSS_COMPILE)gcc $(CFLAGS) -o "$(OUT)/onutik-persist-d" persistd.c persist.c
