# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 Thalles Campagnani
#
# Build of the free K3 DDR PHY PMU training firmware (ARCv2 EM, RF16) that
# only needs this directory: the files generated from docsClean are kept in
# gen/. Used two ways:
#
#   included by the project Makefile, which takes the flags and source
#   lists below (PMU_FW_INCLUDED := 1 before the include);
#
#   standalone, e.g. from the U-Boot build:
#     make -f <src>/pmu-fw.mk CROSS_COMPILE=arc-elf32- O=<dir> \
#          [IMEM=<file>] [DMEM=<file>]
#   produces IMEM (.text, loaded at PHY 0x50000) and DMEM (.rodata + .data,
#   loaded at PHY 0x5a000), both padded to whole halfwords.

PMU_FW_SRC := $(patsubst %/,%,$(dir $(lastword $(MAKEFILE_LIST))))

# docsClean/12, /13: RF16 + hardware mpy/div, no gp small data, on compile
# AND link. -mbarrel-shifter: BARREL_BUILD (AUX 0x7f) = 0x303 (logsRefs/001).
PMU_ARCH_FLAGS := -mcpu=em -mrf16 -mlittle-endian -mcode-density -mbarrel-shifter \
	-mmpy-option=wlh5 -mdiv-rem -mno-sdata
PMU_CFLAGS := -std=gnu11 $(PMU_ARCH_FLAGS) -Os -g -ffreestanding -fno-builtin \
	-fno-common -ffunction-sections -fdata-sections \
	-fno-tree-loop-distribute-patterns -fno-pic \
	-Wall -Wextra -Werror=implicit-function-declaration
PMU_LDFLAGS := $(PMU_ARCH_FLAGS) -nostdlib -nostartfiles -static -Wl,--gc-sections

# sources relative to this directory; libcalls.c is linked last, never with
# LTO (docsClean BR-07)
PMU_COMMON_SRC := arch/start.S hal/timer.c hal/mailbox.c common/log.c common/exception.c
PMU_LIBCALLS := arch/libcalls.c
PMU_TRAIN_SRC := $(sort $(patsubst $(PMU_FW_SRC)/%,%,$(wildcard $(PMU_FW_SRC)/train/*.c))) \
	gen/phypara_fw.c

ifndef PMU_FW_INCLUDED

O ?= .
IMEM ?= $(O)/train.imem.bin
DMEM ?= $(O)/train.dmem.bin

CC := $(CROSS_COMPILE)gcc
OBJCOPY := $(CROSS_COMPILE)objcopy

OBJDIR := $(O)/pmu-fw-obj
OBJS := $(addprefix $(OBJDIR)/,$(addsuffix .o,$(basename $(PMU_COMMON_SRC) $(PMU_TRAIN_SRC))))
LIBCALLS_OBJ := $(OBJDIR)/$(basename $(PMU_LIBCALLS)).o
ELF := $(OBJDIR)/train.elf

.PHONY: all
all: $(IMEM) $(DMEM)

$(OBJDIR)/%.o: $(PMU_FW_SRC)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(PMU_CFLAGS) -I$(PMU_FW_SRC) -I$(PMU_FW_SRC)/gen -MMD -c $< -o $@

$(OBJDIR)/%.o: $(PMU_FW_SRC)/%.S
	@mkdir -p $(dir $@)
	$(CC) $(PMU_ARCH_FLAGS) -I$(PMU_FW_SRC) -c $< -o $@

$(ELF): $(OBJS) $(LIBCALLS_OBJ) $(PMU_FW_SRC)/arch/pmu.ld
	$(CC) $(PMU_LDFLAGS) -Wl,-T,$(PMU_FW_SRC)/arch/pmu.ld -o $@ $(OBJS) $(LIBCALLS_OBJ) -lgcc

# one 16-bit value per PHY register slot: pad to a whole halfword
define pmu_fw_image
	$(OBJCOPY) -O binary $(2) $< $@
	@if [ $$(( $$(wc -c < $@) % 2 )) -ne 0 ]; then printf '\0' >> $@; fi
endef

$(IMEM): $(ELF)
	@mkdir -p $(dir $@)
	$(call pmu_fw_image,,-j .text)

$(DMEM): $(ELF)
	@mkdir -p $(dir $@)
	$(call pmu_fw_image,,-j .rodata -j .data)

-include $(OBJS:.o=.d)

endif
