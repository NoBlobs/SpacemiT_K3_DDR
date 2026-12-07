# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 Thalles Campagnani
#
# Free PMU firmware for the SpacemiT K3 DDR PHY (ARCv2 EM, RF16).
#
#   make [CROSS_COMPILE=arc-elf32-]   build all firmware images
#   make check                         audit ELF images (docsClean BR-10)
#   make test                          native unit tests
#   make fsbl [FW=probe|train]         build the legacy SpacemiT-tree FSBL with that
#                                      firmware (mainline: docs/uboot-spl/build-and-stage.rst)

TOOLCHAIN_DIRS := $(wildcard $(CURDIR)/tools/toolchain/*/bin $(CURDIR)/tools/toolchain/*/*/bin \
	/opt/zephyr-sdk*/gnu/arc-zephyr-elf/bin \
	/opt/zephyr-sdk*/arc-zephyr-elf/bin /opt/arc*/bin)
ifeq ($(origin CROSS_COMPILE),undefined)
CROSS_COMPILE := $(firstword \
	$(foreach d,$(TOOLCHAIN_DIRS), \
		$(foreach p,arc-elf32- arc-snps-elf- arc-zephyr-elf-, \
			$(if $(wildcard $(d)/$(p)gcc),$(d)/$(p)))) \
	$(foreach p,arc-elf32- arc-snps-elf- arc-zephyr-elf- arc-linux-gnu-, \
		$(if $(shell command -v $(p)gcc 2>/dev/null),$(p))))
endif

CC      := $(CROSS_COMPILE)gcc
OBJCOPY := $(CROSS_COMPILE)objcopy
OBJDUMP := $(CROSS_COMPILE)objdump
NM      := $(CROSS_COMPILE)nm
PYTHON  ?= python3 -I
HOSTCC  ?= gcc

UBOOT_DIR ?= $(abspath ../u-boot_SpacemiT_K3)
FW        ?= train

B := build

# flags and source lists shared with the standalone build (src/pmu-fw.mk,
# used by U-Boot); the files generated from docsClean live in src/gen/
PMU_FW_INCLUDED := 1
include src/pmu-fw.mk

ARCH_FLAGS := $(PMU_ARCH_FLAGS)
CFLAGS := $(PMU_CFLAGS) -Isrc -Isrc/gen
ASFLAGS := $(ARCH_FLAGS) -Isrc
LDFLAGS := $(PMU_LDFLAGS) -Wl,-T,src/arch/pmu.ld

MSGBLK_H := src/gen/common/msgblk_fields.h

COMMON_SRC := $(addprefix src/,$(PMU_COMMON_SRC))
LIBCALLS := $(addprefix src/,$(PMU_LIBCALLS))

PROBE_SRC := src/probe/main.c
CSRDUMP_SRC := src/csrdump/main.c src/gen/phypara_fw.c
CSRSCAN_SRC := src/csrscan/main.c
PLLPROBE_SRC := src/pllprobe/main.c
TRAIN_SRC := $(addprefix src/,$(PMU_TRAIN_SRC))

FIRMWARES := probe csrdump csrscan pllprobe train

.PHONY: all check test fsbl docs clean
all: $(foreach f,$(FIRMWARES),$(B)/$(f)/$(f).imem.bin)

$(MSGBLK_H): docsClean/appendix-message-block-fields.md tools/gen_msgblk.py
	@mkdir -p $(dir $@)
	$(PYTHON) tools/gen_msgblk.py $< $@

NEED_CC = @test -n "$(CROSS_COMPILE)" || { echo "No ARCv2 toolchain found: install one (e.g. AUR zephyr-sdk-gnu-toolchain-arc-zephyr-elf-bin) or set CROSS_COMPILE=" >&2; exit 1; }

$(B)/obj/%.o: src/%.c $(MSGBLK_H)
	$(NEED_CC)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -MMD -c $< -o $@

src/gen/phypara_fw.c: docsClean/appendix-phypara-order.md tools/gen_phypara.py
	@mkdir -p $(dir $@)
	$(PYTHON) tools/gen_phypara.py --fw $< $@

$(B)/obj/%.o: src/%.S
	$(NEED_CC)
	@mkdir -p $(dir $@)
	$(CC) $(ASFLAGS) -c $< -o $@

obj = $(patsubst src/%,$(B)/obj/%.o,$(basename $(1)))

# libcalls.o is linked last and never with LTO (docsClean BR-07).
define FW_RULES
$(B)/$(1)/$(1).elf: $(call obj,$(COMMON_SRC) $(LIBCALLS) $(2)) src/arch/pmu.ld
	@mkdir -p $$(dir $$@)
	$$(CC) $$(LDFLAGS) -Wl,-Map,$(B)/$(1)/$(1).map -o $$@ \
		$(call obj,$(COMMON_SRC) $(2)) $(call obj,$(LIBCALLS)) -lgcc

$(B)/$(1)/$(1).imem.bin: $(B)/$(1)/$(1).elf tools/mkfw.py
	$$(PYTHON) tools/mkfw.py --objcopy $$(OBJCOPY) $$< $(B)/$(1)/$(1)
endef

$(eval $(call FW_RULES,probe,$(PROBE_SRC)))
$(eval $(call FW_RULES,csrdump,$(CSRDUMP_SRC)))
$(eval $(call FW_RULES,csrscan,$(CSRSCAN_SRC)))
$(eval $(call FW_RULES,pllprobe,$(PLLPROBE_SRC)))
$(eval $(call FW_RULES,train,$(TRAIN_SRC)))

check: all
	@for f in $(FIRMWARES); do \
		OBJDUMP=$(OBJDUMP) NM=$(NM) tools/audit.sh $(B)/$$f/$$f.elf || exit 1; \
	done

test: $(MSGBLK_H)
	@$(MAKE) -C tests HOSTCC=$(HOSTCC) GEN=$(abspath src/gen)

# experiment firmwares (anything but train) stop SPL after the PMU run
FSBL_FRAG ?= $(if $(filter train,$(FW)),configs/k3_freefw.config,configs/k3_freefw_probe.config)

fsbl: $(B)/$(FW)/$(FW).imem.bin
	tools/build_fsbl.sh $(UBOOT_DIR) $(abspath $(B)/$(FW)/$(FW)) $(FSBL_FRAG)

# HTML documentation (only on request): see docs/README.md
docs:
	@$(MAKE) -C docs html

clean:
	rm -rf build
	@$(MAKE) -C tests clean

-include $(shell find $(B)/obj -name '*.d' 2>/dev/null)
