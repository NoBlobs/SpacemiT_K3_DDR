<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
<!-- Copyright (C) 2026 Thalles Campagnani -->
# 025 — Plan B baseline: free DevInit + LPCA only, DDRC on, memtest

- **Date:** 2026-12-06
- **Goal:** Start the software-training plan (plan.md, Fase P): see what the DRAM returns to CPU reads after our DevInit with only pre-training delays.
- **Hypothesis tested:** after DevInit + LPCA the DRAM answers reads through the DDRC (some data comes back), even without WrLvl / RxEn / RdDQS / WrDq.
- **FSBL:** `k3_freefw_planb.config` (`K3_DDR_FREE_VERIFY=y`, `K3_DDR_FREE_SEQ_CTRL=0x1001`), sha256 in `r38/FSBL.sha256`
- **Configuration:** 6400 MT/s, 2 ranks, `/dev/ttyUSB1`

## Procedure

1. `r37`: first attempt. The SPL appended the `SequenceCtrl` override
   (`0x58008`) at the end of `io_override_table`; `lpddr_training_table_init()`
   consumes that table in order, so the entry was never applied and the PMU
   ran `0x125f` (stopped in RdDQS by the 024 probe).
2. Fix in U-Boot `drivers/ddr/spacemit/k3/lpddr5_init.c`
   (`build_lpddr5_io_para()`): insert the `0x58008` entry before the first
   entry with a higher offset (`0x58031`).
3. `r38`: PMU runs DevInit and LPCA only (stages 0 and 12, `status = 0` on both
   PHYs, 604 ms); the SPL activates the DDRC and runs `k3_ref_memtest()`.

## Result

- The override works: only stages `0` and `12` run.
- The DDRC comes up and CPU reads return data, but nothing written:

  | Address | read | reread |
  |---|---|---|
  | `0x102000000` | `00008300` | `81100400` |
  | `0x102000004` | `d003001b` | `3cb65583` |
  | `0x102000040` | `00000000` | `81100000` |
  | `0x102000044` | `d003001b` | `3cb60083` |

  - First reads repeat with a **64-byte period** (`+0x04` and `+0x44` both
    `d003001b`, `+0x0c` and `+0x4c` both `c4010039`, …): one burst of the same
    content for every 64-byte block, so the writes did not land and/or the
    read returns the same burst.
  - A second read gives a different value with some bits in common
    (`3cb65583` vs `3cb60083`): the capture is unstable.
- After the 24th printed error the SPL stops responding (no further output in
  88 s, although the test is 8 MiB): a CPU read most likely stalled the bus.

## Conclusion

1. **Confirmed:** after our DevInit + LPCA the DRAM path returns data to the
   CPU (not all zeros / all ones), so a CPU-judged training is possible in
   principle.
2. Writes do not land and reads are unstable, as expected with
   `0x01<d>00c/0d = 0` (WrLvl), `0x01<d><l>24/25` from the pre-training table
   (RxEn) and untrained `0x26..29`.
3. Bad reads can hang the bus: every CPU-judged scan must bound the number of
   reads and log progress before each point.
4. Next (Fase P.2): a **write-independent** criterion for RxEn — sweep
   `0x01<d><l>24/25` from the SPL and count words whose value is identical on
   two reads of the same address; then WrLvl/WrDq by write-then-read, then
   `4e`/`4f` as in `015`.

## Documentation updated

- `logsRefs/README.md` — entry `025`
