<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 061 — Lane 0 expected pattern inversion

2026-12-14, r113, PMU0, cold FDL, FT232, 6400 MT/s, 0x100f.
Base 060 plus invert.patch. Fixed outer seeds and packed inner start +36.
No MR changes between phases. On each rank, shots 0–7 used the initial
lane 0 pattern a536, 8–15 wrote its complement 5ac9 to 070024..2b,
16–23 restored a536. No separate PG pulse. Other lanes were controls.

Tags 350/351: shot, readback mismatches, polls, lane 0/1 first PG words.
Tags 352/353: shot << 24 | dbyte << 16 | received, then nine b7:b8 pairs.
All 48 shots had zero readback mismatches and 28 polls. All dbytes
reported 01ff received. No passing lane.

| Lane 0 b7, decimal | Original | Inverted | Restored |
|---|---|---|---|
| Dbytes 0, 2, 3 both ranks | 554–555 | 469–470 | 554–555 |
| Dbyte 1 rank 0 | 512–520 | 512 | 512 |
| Dbyte 1 rank 1 | 512 | 512 | 512 |

On dbytes 0, 2, 3 the counters exchanged ranges reversibly. Dbyte 1
is inconclusive near equal counts. Maximum within-lane b7 span among
controls was 8 on R0 and 1 on R1. This establishes PG sensitivity,
not correct DRAM pattern delivery. WrLvl locked on shot 5, RxEn f/f.
Diagnostic exit ff, SPL -110. No PMU1 validation or memory test.
