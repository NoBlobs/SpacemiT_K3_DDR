<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 062 — Lane 0 constant PHY patterns

2026-12-14, r114, PMU0, cold FDL, FT232, two ranks, 6400 MT/s, 0x100f.
Base 061 plus constants.patch, same delays, MRs and tags. Per rank,
8 shots each with lane 0 PG a536, 0000, ffff, restored a536.
All 64 shots completed in 28 polls with zero readback mismatches.

| Lane 0 b7 (decimal) | Initial | Zero | Ones | Restored |
|---|---|---|---|---|
| Dbytes 0,2,3 both ranks | 554–555 | 765–771 | 253–259 | 554–555 |
| Dbyte 1 R0 | 512–520 | 0 | 1024 | 512 |
| Dbyte 1 R1 | 512 | 0 | 1024 | 512 |

b8 = 1024 minus b7. Constant comparisons suggest about 75% ones on
dbytes 0,2,3 and all zeros on dbyte 1 at this setting. Not a direct
DRAM sample. On dbyte 1, bc was 01ff for zero and 01fe for ones in
all 16 shots per condition. On dbytes 0,2,3 it was 01fe only at b7=771
(5 of 16 zero shots per dbyte). The meaning of bc needs clarification.
Maximum control-lane b7 span was 8 on R0, 1 on R1. No valid window
demonstrated for a536. WrLvl locked on shot 5, RxEn f/f. Diagnostic
exit ff, SPL -110. No PMU1 or memory test.
