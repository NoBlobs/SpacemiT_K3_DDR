<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
<!-- Copyright (C) 2026 Thalles Campagnani -->
# 039 — WrLvl from the docsClean 2574eaf contract with stand-in bursts (cold, 0x100f)

- **Date:** 2026-12-07
- **Goal:** Plan A: run WrLvl before RxEn mode 0, as `2574eaf` requires
  (AH2), and see whether RxEn then finds the gate and the RdDQS compare a
  window.
- **docsClean claim tested:** `07-training-behavior.md` @ `2574eaf`, WrLvl
  (save, sync burst, 19-entry table, Part A, Part B, commit) and the RxEn
  precondition.
- **Firmware:** this tree; hashes in `inputs.sha256`.
- **U-Boot:** mainline + series + `patches-experimental`, fragment
  `k3_free_wrlvl_probe.config` (`SequenceCtrl = 0x100f`, mailbox log).
- **Configuration:** 6400 MT/s, 2 ranks, cold boot over FDL, FT232 console.

## Firmware changes

`src/train/wrlvl.c` rewritten to the contract: 15 saved CSRs (9 named by
docsClean, plus `0x07ff28..2b`, `0x020042/44`), the documented 12-slot sync
burst (`acsm_pack_wrlvl_sync()`, unit-tested), routing, `0x01f093`,
`0x01f005 = 1`, the 19-entry table; Part A (`MR18 | 0x48`, `0x01f0a7 =
0x6300`, one-shot `8`, `0x0300`, 10 one-shots `0x00ff`, `MR18` restore, raw
`0x01<d>0aa` → `0x01<d>02a + r`); Part B (`+0x20`, `% 0x100`, up to 11
steps of `+0x80`, lock on `b7 != 0 → 0`); `- 0x20`, teardown with
`0x020042 = 0x020044 = 0`. Log tag `0x3a0 | rank`.

**Stand-ins** (not given as halfwords, AH1): Part A re-runs the sync burst;
Part B uses the 10-slot 1D RDC burst at entry 200 with `MR33 = MR34 = 0xff`.

## Procedure

`r84`: `tools/bench.sh build/uboot-k3_free_wrlvl_probe/spl/u-boot-spl-mkimage.bin`
over FDL.

## Result

PMU0, all stages `status = 0` up to the probe:

- WrLvl, both ranks, all dbytes: Part A leaves `0x01<d>0aa = 0x2000` (the
  table's start value: no hardware tracking with the stand-in burst);
  Part B reads **`b7 == 0` at every step** (history `0`), no lock, the
  sweep runs to the coarse limit, committed `0x0580`. `E1`: `0x0258..0x0280`.
- RxEn mode 0: on all dbytes now what dbyte 1 did in `r83`: phase 1
  `aa = 0x001f`, phase 2 `b7 == 0` from the first pass (`b8 != 0` on passes
  0–2), history `0xf8`, lock at pass 0, `aa = 0x083e` / `0x181f`, committed
  `0x011f`: the "spurious lock at pass 0" that `2574eaf` describes without
  a valid WrLvl.
- RdDQS probe: all lanes fail, `0bc = 0x1ff`, `b7 + b8 = 180` again on
  dbyte 0 lane 0.

## Conclusion

1. The stand-in bursts do not drive WCK2CK leveling: Part A does not move
   `aa`, Part B sees no compare failure to lock on. The WrLvl result is not
   a trained value, and RxEn falls into the documented spurious lock.
2. Blocked on the Part A / Part B burst halfwords (AH1). The rest of the
   WrLvl code follows the contract and runs to the end on the board.

## Documentation updated

- `docs/questions.md` — AH1 (039 observations)
- `logsRefs/README.md` — entry `039`
