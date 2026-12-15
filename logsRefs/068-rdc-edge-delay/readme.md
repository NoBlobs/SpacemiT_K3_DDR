<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 068 — Per-edge RDC delay scan

2026-12-14, r120, PMU0, cold FDL, FT232. Base 067 plus delay.patch.
Each rank used 32 shots with b5 = 2801 (edge 0), then 32 with 1401
(edge 1). Active delay = base + 0..124 step 4, other = base + 36.
Vref held at seed. Tags 356/357 give shot, repeat and linear offset.
min120.csv reports b7 extrema and first minimum offset per lane.

All 128 launches took 28 polls without monitored readback mismatches.
All 4608 samples had b7+b8 = 1024. No pass, b7 range 469–777.
Dbytes 0,2,3 lane 0 ranged 510–513 on edge 0 and 554–555 on edge 1
on both ranks. Stage 3 diagnostic exit ff, SPL -110. No PMU1 or
memory test. Next vary active edge Vref and delay together.
