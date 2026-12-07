<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
<!-- Copyright (C) 2026 Thalles Campagnani -->
# 027 — Host-assisted free quickboot on mainline U-Boot SPL

- **Date:** 2026-12-06
- **Goal:** Repeat the reference quickboot test (`019`, `026`) with mainline U-Boot and the community K3 SPL/DDR patches instead of the SpacemiT 2022.10 tree.
- **U-Boot:** `U-Boot/u-boot-upstream` (v2027.01-rc3-63-g3257d2b37be) + `U-Boot/u-boot-upstream-patches/patches-community` (series order: `ram/0001`, `spl/0001`–`0004`; one trivial defconfig conflict resolved) on local branch `k3-free-qb`, plus the port in `mainline-free-quickboot.patch` (uncommitted in the submodule); `uboot.rev`
- **Config:** `spacemit_k3_defconfig` + `k3_freeqb_mainline.config`
- **Inputs:** `inputs.sha256` (free firmware IMEM/DMEM, envelope E1 as development fixture)
- **Configuration:** 6400 MT/s, 2 ranks, `/dev/ttyUSB1`

## Port

In `drivers/ram/spacemit/k3/` of the mainline driver:

- `CONFIG_SPL_K3_DDR_FREE_QUICKBOOT` (+ `SPL_K3_DDR_FREE_DMEM`, `SPL_K3_DDR_REF_ENVELOPE` paths);
- `k3_ddr_freeqb_data.S`: `.incbin` of the free firmware DMEM image and the envelope;
- `k3_ddr_phypara.{c,h}`: phypara serialization order generated from docsClean (`tools/gen_phypara.py --fw`);
- `k3_ddr_freeqb.c`: after the mainline pre-training table, load the DMEM image (PHY `0x5a000`), the envelope message block (`SequenceCtrl = 1`, `Quickboot = 1`, trained VREF/DFE/DCA into the MR shadows) and Pass 1/2/3; after the PMU halts, Pass 3 again (keeping the live `0x2004e`), `0x90808/13` from `0x20314/15`, ACSM image, `0xd00e7 = 0x600`, `0xc0080 = 2`, `0xd0000 = 1`; the mainline post-training table is skipped; then the 16 GiB memory test and `hang()`;
- the binman blob `lpddr5_imem.bin` is our `train.imem.bin` (never the vendor file).

Build: `DTC=/usr/bin/dtc` (no `swig` for pylibfdt), `BINMAN_ALLOW_MISSING=1` (no OpenSBI for `u-boot.itb`, not needed). The bootrom image `spl/u-boot-spl-mkimage.bin` (222 016 B, `mkimage -T smtimage`) is staged over FDL like `FSBL.bin`.

## Result

- `r41`: the bootrom accepts the mainline image over FDL and the SPL starts; the capture stopped early on a harmless `clk_register: failed` line (bench stop pattern).
- `r42`: both PMU runs end OK; live state as in `019` (`0x2000a = 0x87/0x85`, `0x1000c/0d = 0x99/0x99` and `0x98/0x97`, DLL `0x2004e = 0x0c/0x0d`); ACSM read-back 0 differences; **memtest 0 errors in 2 097 152 words, 0 unstable**, ~0.9 s from SPL start to the end of DDR init.

## Conclusion

1. **Confirmed:** the free firmware quickboot works on mainline U-Boot SPL with the community K3 driver, with no SpacemiT blob and no 2022.10 tree.
2. Only one boot so far; repeat for the 10-boot criterion.
3. The mainline driver is the natural home for the end goal (free training + persistence + quickboot): it already has the controller, PHY tables and PMU mailbox; what is missing is the saved-result persistence (DDRT envelope) and our training stages.

## Documentation updated

- `logsRefs/README.md` — entry `027`
