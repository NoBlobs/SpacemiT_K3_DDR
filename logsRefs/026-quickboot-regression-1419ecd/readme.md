<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
<!-- Copyright (C) 2026 Thalles Campagnani -->
# 026 — Host-assisted quickboot regression from commit `1419ecd`

- **Date:** 2026-12-06
- **Goal:** Re-check the reference quickboot (`019`: 10 of 10 clean) on the current code.
- **FSBL:** `k3_freefw_qb_e1.config` (envelope E1), sha256 in `r39/` and `r40/`
- **Configuration:** 6400 MT/s, 2 ranks, `/dev/ttyUSB1`

## Result

| Run | Firmware | Result |
|---|---|---|
| `r39` | HEAD `1419ecd` | PMU0 quickboot ends `0x07`, then the SPL hangs in the DDRC activation polls (`swstat`/`dfistat`); PMU1 never starts. During quickboot `0x2000a = 3`, `0x1000c = 0` (reset values; `019`: `0x87`, `0x99`) |
| `r40` | standalone restore disabled (`QB_STANDALONE` unset) | memtest 0 errors in 2 097 152 words, `test_pattern` 0 errors, 648 ms; `0x1000c/0d` = `0x99/0x99` (PHY0), `0x98/0x97` (PHY1) |

## Conclusion

1. **Cause:** `1419ecd` started Fase F (standalone quickboot): `quickboot_run()`
   restored Pass 1/2/3 and QBPll from DMEM `0x80000400`. In the host-assisted
   flow the SPL writes those CSRs itself and DMEM holds no phypara, so the
   PMU overwrote the restored state. This also explains why the SPL stalled
   after PMU0 in `023` (`r35`).
2. **Fix:** the DMEM restore, the `0x90808/13` recompute and the extra
   `0x2f052` pulses are compiled only with `QB_STANDALONE` (off by default)
   until Fase F provides phypara in DMEM.
3. Host-assisted quickboot is clean again (1 boot).
