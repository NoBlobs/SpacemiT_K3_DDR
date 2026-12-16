<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 120 — Verify cold bursts after complete SRAM writes

2026-12-15, cold FDL, FT232, PMU0. Base 119 plus verify.patch.
All 23 launches (480–486) completed with zero SRAM mismatches,
20041/2a = 0/1. MR28 took 10 polls per unit. Full table bursts
used 118 slots each and took 133 polls. DRAM acceptance is unconfirmed.
WrLvl locked on all pairs. RxEn locked in 15 passes per unit.
R0 0451/0479/0471/044f and R1 0459/0479/0475/0453, spreads 42/38.
R0 D1 and R1 D2/D3 were two steps above the AN4 observations.
All 65536 samples complete, all missing masks ff. Rising minima
510/512/510/510, falling 469/504/469/469 except D1 at 506 in two rows.
No passing point. Diagnostic exit, SPL -110.
