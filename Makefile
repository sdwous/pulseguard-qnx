# PulseGuard - build with the QNX SDP 8.0 toolchain.
#
#   source ~/qnx800/qnxsdp-env.sh   # puts qcc on PATH
#   make                            # builds into build/
#
# Default target is the QEMU x86_64 image architecture (gcc_ntox86_64).
# For a Raspberry Pi target use:  make TARGET=gcc_ntoaarch64le

CC      = qcc
TARGET  = gcc_ntox86_64
CFLAGS  = -V$(TARGET) -Wall -Wextra -O2 -Iinclude
BUILD   = build

PROGS   = $(BUILD)/pulseguard $(BUILD)/watchdog_demo $(BUILD)/pgclient

all: $(PROGS)

$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/pulseguard: src/pulseguard.c include/pulseguard.h | $(BUILD)
	$(CC) $(CFLAGS) -o $@ src/pulseguard.c

$(BUILD)/watchdog_demo: src/watchdog_demo.c src/libpg.c \
                        include/pulseguard.h include/pgclient.h | $(BUILD)
	$(CC) $(CFLAGS) -o $@ src/watchdog_demo.c src/libpg.c

$(BUILD)/pgclient: src/pgclient.c src/libpg.c \
                   include/pulseguard.h include/pgclient.h | $(BUILD)
	$(CC) $(CFLAGS) -o $@ src/pgclient.c src/libpg.c

clean:
	rm -rf $(BUILD)

.PHONY: all clean
