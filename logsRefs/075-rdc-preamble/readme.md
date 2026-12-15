<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 075 — Change the RDC preamble

2026-12-14, r127, PMU0, cold FDL, FT232. Base 074 plus preamble.patch.
For the per-rank RDC preamble request MR33/34 = ff/ff and MR31/32 =
00/00 instead of 36/a5 and aa/aa. Earlier RxEn programming unchanged.
Keep the same constant blocks, PG sequence, restoration and tags as 074.

All 24 launches took 28 polls with gates 3/3/0/0 and no PG mismatches.
All 768 main-lane pairs summed to 2048 and matched 074 exactly by rank,
dbyte, shot and lane, including R0 shot 0 dbyte 1 b7 = 313. This does
not establish whether DRAM accepted the writes. Diagnostic exit ff,
SPL -110. No PMU1 or memory test.
