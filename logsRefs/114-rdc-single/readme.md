<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 114 — Separate RDC launches

2026-12-15, cold FDL, FT232, PMU0. Base 113 plus single.patch.
RxEn locked in 15 passes per unit. R0 0453/0475/0471/044f,
R1 0459/0479/0471/0451. Spreads 38/40. D1 R0 was two steps below
the AN4 observation. The other seven matched their ranges.
Each of 24 measurements used 16 separate launches and 48 total polls.
All 768 main-lane pairs totaled 1024 and matched r167 exactly.
No MR33/34 tracking. Diagnostic exit, SPL -110. No eye scan.
