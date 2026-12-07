<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
<!-- Copyright (C) 2026 Thalles Campagnani -->
# 029 — PMU firmware built inside the mainline U-Boot build (patches-ddr)

- **Date:** 2026-12-06
- **Goal:** Check `U-Boot/u-boot-upstream-patches/patches-ddr`: the U-Boot build compiles the free PMU firmware from `drivers/ram/spacemit/k3/pmu-fw` (symlink to `src/`), binman packs IMEM and DMEM, and the driver loads the DMEM image.
- **U-Boot:** pinned mainline + `patches-community` + `patches-ddr` + `patches-ufs` + `patches-freefw` (now `patches-experimental`) (dev path, which no longer loads the DMEM itself)
- **Config:** `spacemit_k3_defconfig` + `k3_freeqb_storage_upstream.config` (`SPL_SPACEMIT_K3_DDR_FW_BUILD=y`)
- **Configuration:** 6400 MT/s, 2 ranks, `/dev/ttyUSB1`

## Firmware side

`src/` was made self-contained: the files generated from docsClean moved
from `build/gen/` to `src/gen/` (tracked), and `src/pmu-fw.mk` builds the
training firmware with make + objcopy only. The project `Makefile` includes
it. Old project build, new project build and the standalone `pmu-fw.mk`
build give identical images (IMEM `49d48eeb…`, DMEM `3e886032…`);
`make check` and `make test` pass.

## Builds

| Variant | Result |
|---|---|
| `FW_BUILD`, no blob in the build dir | `PMU-FW` step; generated images identical to the project build; `spl-img.map` has `lpddr5-imem` and `lpddr5-dmem` |
| `FW_EXTERNAL` with IMEM only | builds; binman: "missing optional external blobs but is still functional: lpddr5-dmem" |

## Board (r50)

Both PMU runs end OK with the usual live state (DLL `0x0c`/`0x0d`,
`0x1000c/0d` = `0x99/0x99`, `0x98/0x97`); memtest 0 errors in 16 GiB; SPI and
UFS as in `028` r49. The firmware only runs with its `.rodata` present, so
the DMEM image was loaded by the new driver code.

## Conclusion

1. **Confirmed:** U-Boot can build our firmware with the ARC toolchain and
   use it, or take external images; the optional DMEM blob keeps
   IMEM-only images working.
2. The whole stack applied from the pinned mainline reproduces the tested
   tree exactly.
