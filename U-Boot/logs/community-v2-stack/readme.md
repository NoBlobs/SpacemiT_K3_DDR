<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
<!-- Copyright (C) 2026 Thalles Campagnani -->
# Latest community series + our series on the board

- **Date:** 2026-12-07
- **Goal:** Check the stack after moving `patches-community` to the latest
  versions on lore, each series whole.
- **U-Boot:** pinned `3257d2b37be` + `patches-community` (`pinctrl/` Anand
  Moon v3 13 patches, `ddr/` Junhui Liu DDR v2 5 patches, `spl-nor/` Yixun
  Lan v1 5 patches with `0004`/`0005` defconfig context rebased onto DDR v2,
  `boot-dev/` Junhui Liu "Extend SPL boot support" v1 4 patches) +
  `patches-ddr` + `patches-ufs` + `patches-experimental`.
- **Config:** `spacemit_k3_defconfig` + `k3_freeqb_storage_upstream.config`
  (free PMU firmware built from `src/`, E1 envelope quickboot, SPL SPI/UFS
  read check)
- **Board:** 16 GiB LPDDR5, staged over FDL, `/dev/ttyUSB1`

## Result (r53)

| Check | Result |
|---|---|
| DRAM | both PHYs: quickboot run ended 0, ACSM read-back 0 of 4096 differ; 16 GiB |
| memtest | 0 errors in 2097152 words (64 blocks × 64 KiB every 256 MiB), 0 unstable |
| SPI NOR | `w25q64dw`, 8 MiB; two 128 KiB reads at 0x000000 and 0x080000 match (CRC) |
| UFS | HS-G3 ×2; KINGSTON TY7B-128, 31266816 × 4 KiB, LBA1 `EFI PART` |

Same results as r48–r50 on the older community base. The SPL now sets the
QSPI, I2C2 and UART0 pins through the SPL pinctrl driver.

## Builds

`spacemit_k3_defconfig` (SPL 204791 B), the test config (SPL 253191 B) and
`spacemit_k1_defconfig` (SPL 140840 B) build with 0 errors and 0 warnings.
Host tools need `HOSTCFLAGS=-DOPENSSL_ENGINE_STUBS` with the system OpenSSL.

## Not covered

Boot-device detection (`boot-dev/0003`), YMODEM, and loading U-Boot proper:
the experimental `spl_board_init()` halts after the checks.
