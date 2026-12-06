<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
<!-- Copyright (C) 2026 Thalles Campagnani -->
# 021 — DevInit ACSM gate, `0x70000` lane stride, and `0x01<d>0bc` vs `0x01<d><l>b7` comparator probes

- **Date:** 2026-12-06
- **Goal:** Isolate why `CSR[0x01<d><l>b7]` remained `0x0000` across all 1D/2D `RxEn`, `RdDQS`, and `WrDq` sweeps during `SequenceCtrl = 0x125f` cold training.
- **Hypothesis / docsClean claim tested:** `docsClean/07` ("Candidate evaluation, hardware transfer-and-compare, and eye construction") and `docsClean/appendix-phypara-order.md` (Segment 51).
- **FSBL:** `configs/k3_freefw_verify.config` (`K3_DDR_LP5_FREE_FW=y`, `K3_DDR_FREE_VERIFY=y`)
- **Configuration:** 6400 MT/s, 2 ranks, x16, `HdtCtrl = 0x04`, `SequenceCtrl = 0x125f`, `/dev/ttyUSB1`

## Procedure

1. **Run `r24b` (`m5-full-125f-r24b`)**:
   - Fixed `devinit_phase6_2()` in `src/train/devinit.c` so `acsm_reset_ptr()` unlocks ACSM SRAM (`0x20041=0`, `0x2002a=0`, `0x20037[6]=1`) before writing the 18-MR burst + ZQCAL MPC and `acsm_oneshot()` restores the execution mux before `CSR_ACSM_RUN=1`.
   - Fixed pattern-generator lane addressing in `rddqs.c`, `rxen.c`, `wrdq.c` from `0x70000 | (l << 12) | off` to `0x70000 | (l << 8) | off` (`Segment 51` stride `0x100`).
2. **Run `r25` (`m5-full-125f-r25`)**:
   - Added `RFF`-only burst probe (ACSM slots `212..219`, skipping `WFF`) and dumped `0x70065`, `0x70024`, `0x70124` (`0x315`), `0xb6`, `0xb7`, `0xb8`, `0xb9`, `0xba`, `0xbc` (`0x320`–`0x322`).
3. **Run `r26` (`m5-full-125f-r26`) & `r31` (`m5-full-125f-r31`)**:
   - Tested reading `CSR[0x01<d>0bc]` across `RFF`-only (`0x324`), clear via `0x01f0bb = 0x03ff -> 0`, and a 16-step `0x0c`/`0x26` delay sweep (`0x326`) with `0xb9 = 0xba = 0` vs `0xb9 = 0xba = 1`.

## Result

- **`r25` (`0x315`, `0x320`–`0x322`)**:
  - `0x70024 = 0x5a3c`, `0x70124 = 0x5a3c`, and `0x70065 = 0x0000` (after clearing `0x7f065 = 0`).
  - After `RFF`-only (`212..219`, 2 polls): `0x0100b7 = 0`, `0x0101b7 = 0`, while **`0x0100bc = 0x01ff`** (9 bits).
- **`r26` (`0x324`)**:
  - `bc_rff = 0x01ff`, `bc_clr = 0x0000` (cleared by `0x01f0bb = 0x03ff -> 0`).
  - Full `WFF+RFF` at `0x4e = 0x00`, `0x34`, `0x7e` all returned `bc = 0x01ff`.
- **`r31` (`0x325`, `0x326`)**:
  - Pre-training table leaves `0x10024 = 0x0100`, `0x1002a = 0x0200`, `0x1000c = 0x0000`, `0x10026 = 0x0020`, `0x100aa = 0x0000`.
  - When `0x100b9 = 0x100ba = 0`, `0x100bc` is `0x01ff` across all `0x0c` (`0..0xf0`); when `0x100b9 = 0x100ba = 1`, `0x100bc` is **`0x0000`** across all `0x0c` (`0..0xf0`).

## Conclusion

1. **Confirmed:** `devinit_phase6_2()` previously wrote ACSM SRAM with `0x20041=1, 0x2002a=1, 0x20037[6]=0`, so cold-boot `MRW`/`ZQCAL` bursts had been silently ignored until `r24b`.
2. **Confirmed:** Pattern generator per-lane CSRs use `(l << 8)` stride (`0x70024..0x7082b`), not `(l << 12)`.
3. **Refuted (`0xbc` hypothesis):** `CSR[0x01<d>0bc]` is gated statically by `0x100b9`/`0x100ba` (`0x01ff` when `0`, `0x0000` when `1`) rather than reporting live data-eye comparison across delays.
4. **Next:** `E1` Segment 51 shows `0x70065 = 0x01ff` (not `0x0000`) and `0x70061..64 = 0x77aa/0x007e` — `r32` snapshots all 256 registers of `0x10000..ff` and `0x70000..ff` around `RFF`-only with `0x7f065 = 0x01ff` to catch the exact register that latches comparator errors.

## Documentation updated

- `logsRefs/README.md` — entry `021`
