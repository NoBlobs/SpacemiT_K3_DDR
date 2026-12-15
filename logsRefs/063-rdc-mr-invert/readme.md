<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 063 — RDC with MR33/MR34 inversion

2026-12-14, r115, PMU0, cold FDL, FT232, two ranks, 6400 MT/s, 0x100f.
Base 062 plus mr.patch. Fixed PHY patterns and delays. Per rank, after
8 baseline shots, request MR33/MR34 via broadcast MRW (CS mask 3)
before shots 8 (36/a5), 16 (c9/5a), 24 (36/a5). No DRAM MR readback.
All 64 shots took 28 polls. No monitored PHY readback mismatches.
WrLvl locked on shot 5, RxEn f/f. All bc masks 01ff.

Dbyte 1 R0 lanes 0–7 had b7 = 512 during shots 8–15, 296 at shot 16
and 256 from shot 17 through restoration and throughout R1. Lane 8
stayed at 512. Lane 0 on dbytes 0,2,3 stayed at 554–555 on both ranks.
The change did not reverse or repeat on R1. Repeat the same MRW schedule
with 36/a5 throughout on a fresh boot to test for sequence effects.
No passing window. Diagnostic exit ff, SPL -110. No PMU1 or memory test.
