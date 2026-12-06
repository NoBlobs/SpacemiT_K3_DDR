<!-- SPDX-License-Identifier: GPL-2.0-or-later -->
# 020 — ACSM SRAM write gate (`0x20041 = 0`, `0x2002a = 0`, `0x20037[6] = 1`) and `LPCA`/`WrLvl`/`RxEn` pass

- **Date:** 2026-12-06
- **Goal:** Run the full independent training pipeline (`SequenceCtrl = 0x125f`) on both PMUs and isolate why `acsm_load_burst_p0` at ACSM entry 200 (`0x90082640`) failed read-back.
- **Hypothesis / docsClean claim tested:** `docsClean/06` Stage 7 ("Set bit 6 of PHY CSR `0x20037` for ACSM capture") and `docsClean/07` ACSM entry-200 burst compilation.
- **Firmware:** `train` (`imem` / `dmem` SHA-256 recorded in `fsbl.sha256`)
- **FSBL:** `configs/k3_freefw_verify.config` (`K3_DDR_LP5_FREE_FW=y`, `K3_DDR_FREE_VERIFY=y`)
- **Configuration:** 6400 MT/s, 2 ranks, x16, `HdtCtrl = 0x04`, `SequenceCtrl = 0x125f`

## Procedure

1. **Run `r4` (`m5-full-125f-r4`)**: `acsm_load_burst_p0` called with `0x20041 = 1`, `0x2002a = 1`, `0x20037 = 0x041c` (bit 6 = 0).
2. **Run `r6` (`m5-full-125f-r6`)**: `rxen.c` cleared `0x20041 = 0`, `0x2002a = 0`, and on mismatch set `0x20037 |= BIT(6)` before retrying `acsm_load_burst_p0` (then restored `0x20037 &= ~BIT(6)`, `0x2002a = 1`, `0x20041 = 1` before `acsm_run_oneshot`).
3. **Run `r7` (`m5-full-125f-r7`)**: `acsm.c` set `0x20037 |= BIT(6)` **without** clearing `0x20041`/`0x2002a` (`= 1`).

## Result

- **`r4` (`0x20041=1, 0x2002a=1, 0x20037[6]=0`)**: `wr16(0x90082640, 0x0000)` was ignored; read-back returned uninitialized SRAM (`0xa60b` on PMU1).
- **`r6` (`0x20041=0, 0x2002a=0, 0x20037[6]=1`)**:
  - `PMU0` and `PMU1`: `DevInit` (bit 0), `LPCA` (bit 12), `WrLvl` (bit 1), and **`RxEn` (bit 2)** all completed with **`status = 0`** (`0` SRAM read-back mismatches on both ranks!).
  - `RdDQS` (bit 3) then failed at `acsm_load_burst_p0` (`e=4, k=0`: expected `0x4000`, got `0x8000` left by `RxEn` Rank 1) because `rddqs.c` did not yet unlock ACSM SRAM.
- **`r7` (`0x20041=1, 0x2002a=1, 0x20037[6]=1`)**: `acsm_load_burst_p0` failed again at `(0, 0)` (`0x20037 = 0x041c` before retry).

## Conclusion

**Confirmed hardware contract for PMU ACSM SRAM writes (`0x90082000`–`0x90083ffe`):**
1. Writing to ACSM SRAM from the PMU requires **both** disabling the ACSM burst mux (`CSR[0x020041 + ps] = 0`, `CSR[0x02002a] = 0`) **and** setting `CSR[0x020037]` bit 6 (`|= 0x0040`).
2. Before triggering `acsm_run_oneshot`, `CSR[0x020037]` bit 6 must be cleared (`&= ~0x0040`) and `0x02002a = 1`, `0x020041 + ps = 1` restored.
3. With `0x20037[6]` + `0x20041`/`0x2002a` handled, `DevInit`, `LPCA`, `WrLvl`, and `RxEn` all pass (`status=0`) on both PMUs. (Note: in earlier Experiment 019, `burst_build(2)` appeared to pass only because the host had already pre-loaded `E1`'s identical bytes into `0x41320`.)

## Documentation updated

- `logsRefs/README.md` — entry `020`
