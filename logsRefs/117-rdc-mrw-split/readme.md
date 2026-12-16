<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 117 — Five separate MRW launches per rank

2026-12-15, cold FDL, FT232, PMU0. Base 116 plus split.patch.
All four direct loads verified. Tags 471 and 472 reported one poll
per command for both ranks. Completion does not prove DRAM acceptance.
RxEn locked in 15 passes per unit. R0 0451/0475/046f/044d,
R1 0455/0477/0471/044d. R0 D1–3 and R1 D3 were two steps below AN4.
All 65536 lane measurements were complete. No Vref or delay mismatch.
All 16 missing masks were ff. Rising minima 510/512/510/510.
Falling minima 469/504/469/469 except D1 at 506 in two rows.
No error-free sample. Diagnostic exit, SPL -110.
