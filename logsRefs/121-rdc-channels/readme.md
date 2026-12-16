<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 121 — RDC setup by channel and rank

2026-12-15, cold FDL, FT232, PMU0. Base 120 plus channels.patch.
All 23 cold launches completed without SRAM mismatches. RxEn locked
in 15 passes per unit. R0 0455/0477/0471/044f, R1 0457/047b/0473/0451.
R0 D0 was two steps above AN4. Spreads 40/42.
Tags 473/474 confirmed 3/0/f0 and 0/3/0f on both ranks. Four polls
per launch, both-channel restore checks passed before RDC.
All 65536 measurements complete. All missing masks ff. Rising minima
510/512/510/510, falling 469/504/469/469 except D1 at 506 in one row.
No passing point. Diagnostic exit, SPL -110.
