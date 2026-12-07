<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
<!-- Copyright (C) 2026 Thalles Campagnani -->
# SPL SRAM use: stack and early malloc()

- **Date:** 2026-12-07
- **Goal:** Check whether the community SPL layout (512 KiB SRAM: 4 KiB
  header, 256 KiB SPL, 64 KiB PMU firmware, 4 KiB BSS, then early malloc and
  stack) needs all that room for early malloc and stack.
- **Image:** the r56 SPL fastboot image (`../spl-fastboot-uboot`) + test-only
  instrumentation (`instrumentation.c`): the stack area is painted with
  `0xaa` at the start of `spl_board_init_f()`; the report gives the lowest
  touched stack byte and `gd->malloc_ptr` (high-water mark: the early
  allocator never frees). Reported after DRAM init and in
  `spl_perform_board_fixups()` (after fastboot and FIT load, before the
  jump). Full chain run to the U-Boot proper prompt.

## Layout (from `arch/riscv/cpu/start.S`, confirmed on the board)

The SPL has no DRAM stack/heap switch (`SPL_STACK_R`, `SPL_SYS_MALLOC` off):
everything stays in SRAM. The stack is the top `1 << STACK_SIZE_SHIFT` =
16 KiB below `SPL_STACK` (`0xc0880000`); early malloc (128 KiB) and `gd`
sit below it: malloc base `0xc085c000`, `gd` `0xc085bed0`. Between the BSS
end and `gd` nothing is used (test layout: BSS end `0xc0859000`, ~11 KiB;
community layout: BSS end `0xc0852000`, ~40 KiB).

## Result (r59; r58 same malloc values)

| Point | Stack (of 16384 B) | Early malloc (of 131072 B) |
|---|---|---|
| after DRAM init | 3136 B | 63080 B |
| before jump (after SPL fastboot + FIT load) | 3136 B | 100928 B |

- Stack: 3.1 KiB at most; fastboot does not go deeper than DDR init.
- Early malloc: ~62 KiB for DRAM init (DM, I2C/EEPROM, DDR), ~37 KiB more
  for the USB gadget and fastboot: ~99 KiB, ~30 KiB left.

## Runs

- r57: first instrumentation painted from the BSS end up to the stack and
  overwrote early malloc and `gd` (wrong layout assumption): SPL hung.
- r58: correct painting, but the paint bounds were static variables, which
  live in BSS, cleared again before `board_init_r()`: the "before jump"
  stack number is invalid.
- r59: bounds from constants only: valid.

## Consequence

Early malloc is mostly needed (77 % with fastboot). The SPL size limit can
grow into the unused gap without touching heap, stack or the 64 KiB kept
for the PMU firmware: with BSS right below `gd`, SPL could be ~0x49000
(292 KiB) instead of 0x40000, enough for the fastboot SPL (278881 B).

## Follow-up: SPL limit raised to 0x49000 (r60)

Exactly +40 KiB is not possible: BSS would end at `0xc085c000`, over `gd`
(`0xc085bed0`-`0xc085c000`). +36 KiB is used instead, in
`U-Boot/configs/k3_freeqb_fastboot.config`:

| | community | now |
|---|---|---|
| `SPL_MAX_SIZE` / `SPL_SIZE_LIMIT` / `SPL_PAD_TO` | `0x40000` | `0x49000` |
| PMU firmware room (64 KiB) | from `0xc0841000` | from `0xc084a000` |
| `SPL_BSS_START_ADDR` (4 KiB) | `0xc0851000` | `0xc085a000` (BSS ends `0xc085a670`) |
| `gd` / early malloc / stack | unchanged | unchanged; 3.8 KiB between the BSS room and `gd` |

r60: the SPL fastboot image (278881 B, now within the limit without the
test-only 0x50000) boots the full chain: quickboot 16 GiB, SPL fastboot,
`u-boot.itb`, U-Boot proper prompt, `scsi scan` finds the KINGSTON UFS.
