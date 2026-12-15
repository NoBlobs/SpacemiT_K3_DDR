<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 098 — AN9 per-unit RxEn

2026-12-15, r150, PMU0, cold FDL, FT232. Base 096 plus an9.patch.
All four closing launches (3e5) requested 58/0d/00 and finished in
three polls without direct SRAM mismatch logs. No DRAM acknowledgement.
Phase 2 took 18/15 passes on A/B, commits 0421/04e1/045f/0421 on
both ranks. All 768 data-lane RDC pairs matched 096.

Decode 3e6 only after RxEn starts (earlier WrLvl uses the same tag).
All 16 snapshots gave a3 = 0000/000c/0000/000c by dbyte and
0f/00/57 = 1006/0006/0000. AN9 lists 0b33/0b3f and 1089/0005/0001.
Active b5 = 1, inactive b5 = 0 as intended. Chapter 07 describes
post-training restoration. Verify stage boundaries before changing
receiver state. Diagnostic exit ff, SPL -110. No PMU1 or memory test.
