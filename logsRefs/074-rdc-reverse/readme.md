<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 074 — Reverse constant MRW blocks

2026-12-14, r126, PMU0, cold FDL, FT232. Base 073 plus reverse.patch.
MR33/34 requests ff, 00, ff after the same 36/a5 preamble per rank.
PG 0000 twice then ffff twice per block. Same tags as 073.

All 24 launches took 28 polls, gates 3/3/0/0 and zero PG mismatches.
All 768 data-lane b7/b8 pairs summed to 2048 and matched 073 exactly
by rank, dbyte, shot and lane, including R0 shot 0 dbyte 1 b7 = 313.
The reversed requests had no observable effect at these settings.
Both runs shared the initial pattern setup. Change only that next.
Diagnostic exit ff, SPL -110. No PMU1 or memory test.
