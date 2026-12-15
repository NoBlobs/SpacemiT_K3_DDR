<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 064 — RDC repeated MRW control

2026-12-14, r116, PMU0, cold FDL, FT232. Base 063 plus control.patch.
Same broadcast MR33/34 schedule at shots 8, 16 and 24 per rank, with
36/a5 throughout. All 64 RDC runs completed in 28 polls with zero
monitored PHY mismatches. All 256 bc masks were 01ff.

Lane 0 b7 on dbyte 1 was 520 at R0 shot 0 and 512 for the remaining
63 shots. Dbytes 0,2,3 stayed at 554–555. Repeating the commands alone
did not reproduce the drop in 063. No DRAM MR readback. Move the
complement to shot 8 next to check whether the transition moves too.
Stage 3 diagnostic exit ff, SPL -110 before serial capture timeout.
No PMU1 or memory test.
