<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
<!-- Copyright (C) 2026 Thalles Campagnani -->
# SPI and UFS patches on mainline U-Boot (read-only SPL test)

- **Date:** 2026-12-06
- **Goal:** Check whether `U-Boot/u-boot-upstream-patches/patches-spi` and `patches-ufs` work on mainline, and fix them if not.
- **U-Boot:** `U-Boot/u-boot-upstream` branch `k3-free-qb` (community patches, `027`) + the 21 SPI/UFS patch files + the fixes below; full working-tree diff in `mainline-all.patch` (includes the `027` quickboot port)
- **Config:** `spacemit_k3_defconfig` + `k3_freeqb_storage_mainline.config`
- **Configuration:** free quickboot from envelope E1 (`027`), then a read-only storage check in `spl_board_init()`; `/dev/ttyUSB1`

## Test (read-only, no write or erase)

- SPI NOR: `spi_flash_probe(0, 0, 0, 0)`; read 128 KiB at `0x000000` and `0x080000` twice each, compare CRC32.
- UFS: `ufs_probe()`, `scsi_scan(false)`, `blk_dread()` LBA 0–1, print the GPT signature at LBA 1.

## What was broken and the fixes

The 21 patch files apply cleanly, but did not build or work:

| # | Problem | Fix |
|---|---|---|
| 1 | `cmd/scsi.c`: the patch hunk lost `if (argc >= 2) { if (strcmp(argv[1], "erase") == 0) {` in `do_scsi()` (syntax errors) | restored the two blocks |
| 2 | `cmd/scsi.c`: `WATCHDOG_RESET()` (removed in mainline), `hextoul`/`dectoul` undeclared | `schedule()`, `<cyclic.h>`, `<vsprintf.h>` |
| 3 | `k1x_qspi.c`: `slave_plat->cs` is an array in mainline | `cs[0]` |
| 4 | `k1x_qspi.c`: `reg-names` `qspi-base`/`qspi-mmap` and clock order of the vendor DT; mainline `k3.dtsi` has `QuadSPI`/`QuadSPI-memory` and `qspi_en` before `qspi` | look up by name (mainline names first, vendor names as fallback), index as last resort |
| 5 | `ufs-spacemit-k3.c`: `.bind` calls `ufs_scsi_bind()`, removed from mainline (the UFS uclass binds the SCSI child) | dropped `.bind` |
| 6 | `spl_ufs.c`: `BOOT_DEVICE_UFS` missing on RISC-V | added to `arch/riscv/include/asm/spl.h` |
| 7 | no UFS node in the mainline K3 DT | `ufs@c0e00000` in `spacemit-k3-u-boot.dtsi` (APMU `CLK_APMU_UFS_ACLK`/`REFCLK`, `RESET_APMU_UFS_ACLK`, `ref-clk-freq = 19200000`); `bootph-pre-ram` on `qspi` and `flash@0` |
| 8 | `drivers/clk/spacemit/clk-k3.c` implements `CLK_APMU_UFS_ACLK` but not `CLK_APMU_UFS_REFCLK` (only in the binding): `fail to enable ufs refclk, ret=-2` (r43) | `ufs_refclk` = `pll1_d64_38p4` / 2 (19.2 MHz), as the vendor clock driver |
| 9 | every UFS query returned `OCS:15` (r44, r45): in SPL, `flush_dcache_range()`/`invalidate_dcache_range()` are no-ops (the Zicbom block size is read only by `CONFIG_IS_ENABLED(RISCV_ISA_ZICBOM)` code, false in SPL, and the SPL DTB has no CPU node), while `harts_early_init()` enables the D-cache: DMA masters see stale descriptors | K3 SPL overrides of both functions in `arch/riscv/cpu/k3/spl.c` with `cbo.flush` / `cbo.inval` on 64-byte lines (`riscv,cbom-block-size` of `k3.dtsi`) |
| 10 | Kconfig loops forever on `SPL_UFS_RAW_U_BOOT_SECTOR` (no default) when stdin is closed (filled `/tmp`) | set in the config fragment |

## Result

| Run | SPI | UFS |
|---|---|---|
| r43 | `w25q64dw`, 8 MiB; both reads equal (`6c6853c2`, `e4c99734`) | refclk `-ENOENT` |
| r44 | same | link up, queries `OCS:15` |
| r45 | same | same (`enable_caches()` has no effect in SPL: block size 0) |
| r46 | same | HS-G3 ×2 FAST; `KINGSTON TY7B-128`, 4096-byte blocks (print garbled by tiny printf) |
| r47 | same | same; 31 266 817 blocks (~128 GB), read 2 blocks, **LBA1 `EFI PART`** |

Quickboot memtest 0 errors in every run.

## Conclusion

1. **SPI NOR and UFS read correctly from mainline SPL** with the patches plus fixes 1–10.
2. Fix 9 is a mainline K3 SPL bug independent of these patches: any DMA driver in SPL is affected.
3. Not done: `common/spl/spl_mtd.c` and `env/ufs.c` from the patches are not wired into any Makefile/Kconfig (and `spl_mtd.c` defines `spl_spi_load_image`, like `spl_spi.c`); no write/erase was tested; booting U-Boot proper from SPI/UFS not tested. `k1x_qspi` prints `clk qspi_*clk already disabled` (harmless).

## Follow-up: upstream-ready series (r48, r49)

- `r48`: mainline `fsl_qspi` (`CONFIG_FSL_QSPI`, `spacemit,k1-qspi`
  fallback) instead of `k1x_qspi`: identical SPI reads (`6c6853c2`,
  `e4c99734`), no clock warnings. The vendor QSPI/SPI drivers are not
  needed.
- The UFS driver was rewritten as `drivers/ufs/ufs-spacemit.c` (420 lines,
  GPL-2.0) using the UFS core unchanged; the received `scsi.c` change
  `lba = capacity + 1` was a bug (mainline already adds 1).
- `r49`: the 6-patch series `U-Boot/u-boot-upstream-patches/patches-ufs`
  (+ `patches-freefw` (now `patches-experimental`) for the test): SPI as r48; UFS probed by
  `scsi_scan()` alone, HS-G3 ×2 FAST with the core power-mode defaults,
  **31 266 816 blocks** (correct count), LBA1 `EFI PART`.
