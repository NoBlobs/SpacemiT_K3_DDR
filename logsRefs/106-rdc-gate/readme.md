<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 106 — Relative RxEn gate sweep

2026-12-15, cold FDL, FT232, PMU0. Base 105 plus gate.patch.
Used the archived r159 SPL. Each rank ran 13 offsets (-192 to +192
in steps of 32) relative to each dbyte's own trained gate at seed Vref.
All 26 gate checks and both restorations passed (430–433).
52 rows of 128 taps across 32 data lanes gave 212992 valid pairs.
All 208 missing masks were ff. Rising minima 510/512/510/510,
falling 469/504/469/469 except D1 R0 falling at 506 in four rows.
No error-free point. This grid tests a common shift, not a correction
to inter-dbyte skew. Diagnostic exit, SPL -110. No 2D or memory test.
