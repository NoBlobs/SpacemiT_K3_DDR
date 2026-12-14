<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 048 — RxEn mode 0 status check

2026-12-14, r98, PMU0, cold FDL, FT232, two ranks, 6400 MT/s,
0x100f. Same as 047 plus rxen.patch. Both ranks reported 0010000f
(16 passes, all four dbytes), stage 2 status zero as in r97. R0
dbyte 0 changed from 03a1 to 0421. The incomplete-mask path was
covered by test_rxen using r96 masks, not exercised on this boot.

Part A final A0 and A1 2000/1c18, B0 1c2a/200a, B1 1c2c/200a.
All 44 Part B steps had active b7/b8 = 10/0, lock masks zero,
WrLvl status 3. RDC polls 284/18/28 across 64 taps per window.
No usable window. Diagnostic exit ff, SPL -110. No memtest.
