<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
<!-- Copyright (C) 2026 Thalles Campagnani -->
# `patches-qspi` alone on the community series

- **Date:** 2026-12-07
- **Goal:** Check that `patches-qspi/0001` ("Make the QSPI flash available in SPL") works by itself, without `patches-ddr`, `patches-ufs` or `patches-experimental`.
- **U-Boot:** fresh clone at the pinned `3257d2b37be` + `patches-community` + `patches-qspi/0001` + one test-only commit (`test-only-qspi-read.patch`, not for submission).
- **Config:** `spacemit_k3_defconfig` + `qspi-test.config` (SPL SPI NOR support, SPL size 0x50000)
- **Board:** `/dev/ttyUSB1`, staged over FDL

## Test

The test-only commit reads the NOR flash at the start of
`spl_board_init_f()` and halts, before DRAM init, so no PMU firmware is
needed (binman got a 64-byte zero placeholder for `lpddr5_imem.bin`):
`uclass_get_device(UCLASS_SPI_FLASH, 0)`, two 64-byte reads at offset 0,
compare, dump 32 bytes.

Control (r52): same tree and identical `.config`, with the QSPI patch
reverted; its SPL DTB has no SPI node.

## Result

| Run | QSPI patch | Probe | Reads |
|---|---|---|---|
| r51 | applied | 0 (`fsl_qspi` + `spi_nor_scan` OK) | 0, repeat equal; `f0 14 07 b0 01 00 01 00 4e 4f 52 46 …` ("NORF" at 0x08) |
| r52 | reverted | -19 (`-ENODEV`) | — |

The patch alone is what makes the flash reachable in SPL.

## Notes

- With plain `spacemit_k3_defconfig` the patch has no effect: SPL SPI
  flash support is off there. It needs `SPL_SPI`, `SPL_DM_SPI`,
  `SPL_SPI_FLASH_SUPPORT`, `SPL_DM_SPI_FLASH`, `SPL_SPI_MEM` (and a larger
  SPL size limit).
- Host tools failed to link against the system OpenSSL (ENGINE API
  removed); built with `HOSTCFLAGS=-DOPENSSL_ENGINE_STUBS`. Unrelated to
  the patch.

## Outcome

`patches-qspi` was dropped: Yixun Lan's "riscv: spacemit: k3: Enable boot
with SPI NOR flash" v1 (2026-11-22, Reviewed-by/Tested-by Guillaume La
Roque) already carries the same `bootph-pre-ram` on `&qspi` / `flash@0` and
the same SPL SPI options, plus pinctrl and boot from SPI NOR. It is now in
`patches-community/spl-nor/` (with its prerequisite, Anand Moon's SPL
GPIO/pinctrl series (v3), in `patches-community/pinctrl/`).
