<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
<!-- Copyright (C) 2026 Thalles Campagnani -->
# SPL fastboot: U-Boot proper over USB, UFS seen from U-Boot proper

- **Date:** 2026-12-07
- **Goal:** Load U-Boot proper without writing any storage: the BootROM
  stages SPL over FDL, then SPL itself serves fastboot on the same USB port
  and boots the `u-boot.itb` sent to it. Then check, read-only, that U-Boot
  proper sees the UFS and something bootable on it.
- **U-Boot:** the r53 stack (`../community-v2-stack`) + work in progress, not yet a
  patch (`spl-fastboot-wip.txt`):
  - DT: USB3 port A (DWC3 `0xcad00000`, USB2 PHY `0xcad20000`, the BootROM
    FDL port, address and mode taken from the SpacemiT `k3_spl.dts`) as a
    `peripheral`, `bootph-pre-ram`; not in the upstream `k3.dtsi`, but its
    clock, resets and drivers are in mainline;
  - `board/spacemit/k3/spl.c`: SPL load method for `BOOT_DEVICE_BOARD` (what
    the BootROM USB mode maps to in `boot-dev/0003`): `fastboot_usb_run()`,
    then `spl_load()` from `FASTBOOT_BUF_ADDR` (`0x110000000`).
- **Config:** `spacemit_k3_defconfig` + `k3_freeqb_fastboot.config` (free
  quickboot, USB gadget + DWC3 + K1/K3 USB2 PHY + `SPL_FASTBOOT`, full
  printf in SPL, SPL limit 0x50000, `BOOTDELAY=-1` for the test).
- **OpenSBI:** upstream (`U-Boot/opensbi-upstream`, `d0139edf`),
  `PLATFORM=generic`, `fw_dynamic.bin` (K3 supported upstream).
- **Tool:** `tools/fastboot_chain.py` (both fastboot stages + console
  commands).

## Runs

| Run | What | Result |
|---|---|---|
| r54 | first try | BootROM staging failed mid-transfer, board not in a fresh FDL state (BootROM `max-download-size` is `0x74000`, so not the image size) |
| r55 | SPL fastboot, 1 MiB random file | SPL enumerates as `18d1:4ee0`, `max-download-size 0x08000000`; download OK; not a FIT, so SPL jumps to it as a raw image at `0x102000000`: the faulting halfwords are the first bytes of the file (expected illegal instruction) |
| r56 | SPL fastboot, `u-boot.itb` (1416321 B) | U-Boot proper prompt; 16 GiB; UFS: KINGSTON TY7B-128 at HS-G3 ×2, GPT with `ESP`, `ArchRootFs`, `DebianRootFs`, `bianbu`; `bootflow` finds `efi` on `ufs_scsi.id0lun0` part 1, `/EFI/BOOT/BOOTRISCV64.EFI`, state `ready` |
| r61 | the exact `patches-usb` series (5 patches) + experimental, `k3_freeqb_fastboot.config`; `spi_flash_test.py` | chain OK up to the U-Boot prompt; NOR w25q64dw 8 MiB (4 KiB erase). Last 64 KiB (`0x7f0000`, all `0xff`) backed up to RAM, `fastboot_raw_partition_test` set with `setenv` (no `saveenv`), `fastboot flash test` of 64 KiB random data OK (0.63 s), `sf read` crc32 `09caf9ab` = pattern; restored with `sf update`, crc32 `deab7e4e` = original. First try of the script misparsed `crc32` output (`==> `) before any write; resumed at the prompt (`serial-resume.log`) |

Only read-only commands were typed (`version`, `bdinfo`, `scsi scan`,
`scsi info`, `part list scsi 0`, `bootflow scan -l`, `bootflow list`).
U-Boot read the environment from SPI NOR (bad CRC, defaults). Side effect:
`bootflow scan -l` also hunted the network (DHCP lease from the LAN router,
one TFTP request for `C0A8007A.img`, refused).

## Open points

- DWC3 prints "request … was not queued to ep1in-bulk" around transfers;
  transfers are correct.
- SPL is 278881 B with the free quickboot code (> 256 KiB default limit);
  the fragment raises the limit to `0x49000` (`../spl-sram-usage`). With
  `spacemit_k3_defconfig` alone SPL is 247529 B and fits.
- `bootflow boot` (GRUB from the UFS ESP) not run yet.

## Outcome

The work in progress became the `patches-usb` series
(`U-Boot/u-boot-upstream-patches/patches-usb`, 4 patches): the same DT
nodes (moved before the DDR controller), the same load method, USB fastboot
enabled in `spacemit_k3_defconfig`, fastboot in U-Boot proper flashing the
SPI NOR (`FASTBOOT_FLASH_SPI`, regions from `fastboot_raw_partition_<name>`),
and the Pico-ITX doc. The exact series passed on the board in r61.
