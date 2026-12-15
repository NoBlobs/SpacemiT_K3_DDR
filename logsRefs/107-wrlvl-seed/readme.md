<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 107 — WrLvl Part B tracker conversion

2026-12-15, cold FDL, FT232, PMU0. Base 106 plus seed.patch.
The normalized Part B seeds were 20/f8/0a/2a on both ranks.
All eight pairs locked. D1 locked at index 2, the rest at index 4.
WrLvl finished at 0200/01d8/01ea/020a on both ranks, in the documented
range. RxEn changed to 0421/04a1/0423/0421, A/B 17/14 passes instead
of 18/15. Spread fell from 192 to 128 steps, still above reference.

All 26 gate checks and both restores passed. All 212992 lane samples
had complete counts. All 208 missing masks were ff. Rising minima
510/512/510/510, falling 469/504/469/469 for every offset on both ranks.
No read window. Diagnostic exit, SPL -110. No 2D or memory test.
