<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 065 — Earlier RDC pattern change

2026-12-14, r117, PMU0, cold FDL, FT232. Base 064 plus early.patch.
Broadcast MR33/34 c9/5a before shot 8, then 36/a5 before shots 16
and 24 per rank. All 64 RDC runs took 28 polls with zero monitored
PHY mismatches. All 256 bc masks were 01ff.

Dbyte 1 R0 lane 0 b7 was 520 at shot 0, 512 at shots 1–7, 296 at
shot 8 and 256 thereafter, including all of R1. Lane 8 stayed at 512.
Dbytes 0,2,3 lane 0 stayed at 554–555. The transition moved eight
shots earlier than in 063, following the changed payload. Neither
restore request reversed it. No DRAM MR readback. Next isolate MR33
by holding MR34 at a5 with identical command timing.
Stage 3 diagnostic exit ff, SPL -110. No PMU1 or memory test.
