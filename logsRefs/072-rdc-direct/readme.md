<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 072 — Direct per-lane PG zero control

2026-12-14, r124, PMU0, cold FDL, FT232. Base 071 plus direct.patch.
Tags 354/355 report shot, nonzero PG words and affected lane mask.
All 72 words read zero before each of 24 launches. All took 28 polls.
All 768 data-lane samples had b7+b8 = 2048.

MR31/32 requested zero, MR33/34 requested 00, ff, 00 in four-shot
blocks per rank. Dbytes 0,2,3 gave b7 = 1530–1542 in every block.
Dbyte 1 gave 313 on R0 shot 0 and zero thereafter, including the ff
blocks. No data lane followed 0 → 2048 → 0. This cannot distinguish
MRW delivery from RDC capture problems. Diagnostic exit ff, SPL -110.
No PMU1 or memory test.
