# Makefile for the wolfCrypt test and benchmark on the AT32UC3L064
#
# Target: UC3-L0 Xplained (AT32UC3L064, AVR32 UC3, big-endian)
# Usage:  make                - build GROUP=sha2 (wolfcrypt_test, wolfcrypt_bench)
#         make GROUP=sha3     - SHA-3 and SHAKE
#         make GROUP=aes      - AES-CBC/CTR/GCM
#         make GROUP=ed25519  - Ed25519 and Curve25519
#         make GROUP=ecc      - ECDSA/ECDH P-256 (SP math)
#         make GROUP=ecc384   - ECDSA/ECDH P-384 (SP math)
#         make GROUP=mldsa44  - ML-DSA-44 verify
#         make all-groups     - every group
#         make clean
#
# Copyright (C) 2006-2026 wolfSSL Inc.

AVR32_GCC_PATH ?= $(HOME)/Projects/tools/avr32/avr32-gnu-toolchain-linux_x86_64
TOOLCHAIN ?= $(AVR32_GCC_PATH)/bin/avr32-
CC = $(TOOLCHAIN)gcc
OBJCOPY = $(TOOLCHAIN)objcopy
SIZE = $(TOOLCHAIN)size
# The toolchain's binutils assert on a non-C locale
export LC_ALL = C

WOLFSSL_ROOT ?= ../../../wolfssl
AVR32_PART ?= uc3l064

GROUPS = sha2 sha3 aes ed25519 ecc ecc384 mldsa44
GROUP ?= sha2
ifeq ($(filter $(GROUP),$(GROUPS)),)
$(error GROUP must be one of: $(GROUPS))
endif
GROUP_UC = $(shell echo $(GROUP) | tr a-z A-Z)

BUILD_DIR ?= ./Build-$(GROUP)

ARCHFLAGS = -mpart=$(AVR32_PART)

CFLAGS = $(ARCHFLAGS) -std=gnu99 -Wall -Os -g
CFLAGS += -ffunction-sections -fdata-sections -fno-strict-aliasing
CFLAGS += -DWOLFSSL_USER_SETTINGS -DWOLFSSL_IGNORE_FILE_WARN
CFLAGS += -DUC3_GROUP_$(GROUP_UC) -DUC3_GROUP_NAME='"$(GROUP)"'
CFLAGS += -DWC_TEST_EXPORT_SUBTESTS -DWOLFSSL_TEST_SUBROUTINE=
CFLAGS += -I. -I$(WOLFSSL_ROOT)
# board.c's small formatter in place of newlib's (about 9 KB of flash)
CFLAGS += -Dprintf=uc3_printf -Dsnprintf=uc3_snprintf
CFLAGS += -MMD -MP $(EXTRA_CFLAGS)

LDFLAGS = $(ARCHFLAGS) -nostartfiles
LDFLAGS += -Wl,--gc-sections -T./linker.ld
ifeq ($(GROUP),mldsa44)
# Verify needs more heap and under 1 KB of stack
LDFLAGS += -Wl,--defsym=STACK_SIZE=0xC00
endif
LIBS = -lm

# One source list for all groups: the algorithms a group leaves out compile
# to nothing. ML-DSA is separate because older wolfSSL has no wc_mldsa.c.
WOLF = $(WOLFSSL_ROOT)/wolfcrypt/src
SRC_WOLF = $(WOLF)/aes.c $(WOLF)/asn.c $(WOLF)/coding.c \
    $(WOLF)/curve25519.c $(WOLF)/ecc.c $(WOLF)/ed25519.c $(WOLF)/error.c \
    $(WOLF)/fe_low_mem.c $(WOLF)/fe_operations.c $(WOLF)/ge_low_mem.c \
    $(WOLF)/ge_operations.c $(WOLF)/hash.c $(WOLF)/hmac.c $(WOLF)/kdf.c \
    $(WOLF)/logging.c $(WOLF)/memory.c $(WOLF)/misc.c $(WOLF)/random.c \
    $(WOLF)/sha256.c $(WOLF)/sha3.c $(WOLF)/sha512.c $(WOLF)/sp_c32.c \
    $(WOLF)/sp_int.c $(WOLF)/wc_encrypt.c $(WOLF)/wc_port.c \
    $(WOLF)/wolfmath.c
ifeq ($(GROUP),mldsa44)
SRC_WOLF += $(WOLF)/wc_mldsa.c
endif

SRC_TEST = $(WOLFSSL_ROOT)/wolfcrypt/test/test.c
SRC_BENCH = $(WOLFSSL_ROOT)/wolfcrypt/benchmark/benchmark.c

objs = $(addprefix $(BUILD_DIR)/$(1)/, $(notdir $(patsubst %.S,%.o,$(2:.c=.o))))
OBJS_COMMON = $(call objs,common,$(SRC_WOLF) startup.S board.c)
OBJS_TEST = $(OBJS_COMMON) $(call objs,test,main.c $(SRC_TEST))
OBJS_BENCH = $(OBJS_COMMON) $(call objs,bench,main.c $(SRC_BENCH))

vpath %.c . $(sort $(dir $(SRC_WOLF) $(SRC_TEST) $(SRC_BENCH)))
vpath %.S .

# A configuration or layout change rebuilds everything. The stamp records
# GROUP, the wolfSSL path and EXTRA_CFLAGS, so a change to any of them in the
# same BUILD_DIR rebuilds too, and the dependency files of an older
# configuration (which can name a wolfSSL tree that is gone) are not read.
CONFIG_ID = $(strip $(GROUP) $(abspath $(WOLFSSL_ROOT)) $(EXTRA_CFLAGS))
CONFIG_STAMP = $(BUILD_DIR)/config.stamp
CONFIG_DEPS = user_settings.h board.h Makefile $(CONFIG_STAMP)

.PHONY: all all-groups clean check-deps FORCE

all: check-deps $(BUILD_DIR)/wolfcrypt_test.hex $(BUILD_DIR)/wolfcrypt_bench.hex
	$(SIZE) $(BUILD_DIR)/wolfcrypt_test.elf $(BUILD_DIR)/wolfcrypt_bench.elf

$(CONFIG_STAMP): FORCE
	@mkdir -p $(dir $@)
	@echo '$(CONFIG_ID)' | cmp -s - $@ || echo '$(CONFIG_ID)' > $@

all-groups:
	@for g in $(GROUPS); do \
	    $(MAKE) --no-print-directory GROUP=$$g BUILD_DIR=./Build-$$g || exit 1; \
	done

check-deps:
	@test -d $(WOLFSSL_ROOT)/wolfcrypt || \
	    { echo "missing $(WOLFSSL_ROOT) (set WOLFSSL_ROOT)"; exit 1; }
	@command -v $(CC) >/dev/null 2>&1 || \
	    { echo "missing $(CC) (set AVR32_GCC_PATH)"; exit 1; }

$(BUILD_DIR)/common/%.o: %.S $(CONFIG_DEPS)
	@mkdir -p $(dir $@)
	$(CC) $(ARCHFLAGS) -c -o $@ $<

$(BUILD_DIR)/common/%.o: %.c $(CONFIG_DEPS)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c -o $@ $<

$(BUILD_DIR)/test/%.o: %.c $(CONFIG_DEPS)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c -o $@ $<

$(BUILD_DIR)/bench/%.o: %.c $(CONFIG_DEPS)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -DBENCH_APP -c -o $@ $<

$(BUILD_DIR)/wolfcrypt_test.elf: $(OBJS_TEST) linker.ld
	$(CC) $(LDFLAGS) -Wl,-Map=$(@:.elf=.map) -o $@ $(filter %.o,$^) $(LIBS)

$(BUILD_DIR)/wolfcrypt_bench.elf: $(OBJS_BENCH) linker.ld
	$(CC) $(LDFLAGS) -Wl,-Map=$(@:.elf=.map) -o $@ $(filter %.o,$^) $(LIBS)

ifeq ($(strip $(shell cat $(CONFIG_STAMP) 2>/dev/null)),$(CONFIG_ID))
-include $(shell find $(BUILD_DIR) -name '*.d' 2>/dev/null)
endif

$(BUILD_DIR)/%.hex: $(BUILD_DIR)/%.elf
	$(OBJCOPY) -O ihex $< $@

clean:
	rm -rf $(addprefix ./Build-,$(GROUPS))
