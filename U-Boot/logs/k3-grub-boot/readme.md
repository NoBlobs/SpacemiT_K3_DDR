<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
<!-- Copyright (C) 2026 Thalles Campagnani -->
# GRUB and Linux from the UFS, with the DisplayPort output

- **Date:** 2026-12-07
- **Goal:** boot GRUB from the UFS ESP with `bootflow` and see whether
  its picture, then the kernel's, reaches the TV.
- **U-Boot:** pristine `u-boot-upstream` (`3257d2b37be`) + community +
  `patches-ddr`, `-ufs`, `-usb`, `-video` (51 commits) +
  `patches-experimental`; `spacemit_k3_defconfig` +
  `../../configs/k3_freeqb_fastboot.config`; boot over USB
  (`tools/fastboot_chain.py`, `grub_boot.py`).
- **Display:** USB-C to HDMI adapter on a TV.

## Runs

| Run | What | Result |
|---|---|---|
| r71 | `scsi scan`, `bootflow scan -l scsi`, `bootflow select 0`, `bootflow boot` (only the UFS, no network) | `ufs_scsi.id0lun0.bootdev.part_1` with efi, `/EFI/BOOT/BOOTRISCV64.EFI`: **GRUB 2.16 menu on the TV** (EFI GOP) and on serial; default entry, SpacemiT kernel 6.18.3: boots to init; the picture goes wrong when Linux starts |
| r72 | same, GRUB entry 6 "Arch Linux Custom (7.4.0-rc4-00052-g85048650de3c)" (mainline) | boots to `/init`; `Console: colour dummy device` (no display driver); the picture goes wrong, then grey right after `clk: Disabling unused clocks` / `PM: genpd: Disabling unused power domains` (1.38 s) |

## Analysis

- U-Boot's frame buffer (`0x4ff800000`, 1920x1080x32, top of DRAM) is
  not reserved for the OS: the EFI memory map hands
  `0x4ff71e000-0x4ffffffff` to Linux as RAM, which reuses it while DPU1
  keeps scanning it out (the garbage).
- With no display driver (mainline) the DPU1/DP1 clocks and the LCD1
  power domain look unused and are switched off (the grey).
- Known fix in U-Boot: a disabled `simple-framebuffer` node (with the
  DPU/DP clocks and the LCD1 power domain) that the board enables with
  `fdt_simplefb_enable_and_mem_rsv()` in `ft_board_setup()`; the
  `/memreserve/` becomes `EFI_RESERVED` in the EFI memory map
  (`efi_dt_fixup`). Linux then keeps the clocks and the domain on through
  simplefb/simpledrm, if the kernel has them. Deferred to the GPU work
  (decided 2026-12-07).
