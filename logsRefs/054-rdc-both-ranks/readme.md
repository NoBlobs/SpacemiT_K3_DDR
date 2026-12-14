<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 054 — 18-slot RDC on both ranks

2026-12-14, r104, cold FDL, PMU0, FT232, 6400 MT/s, 0x100f.
Base 053 plus rdc.patch. Verified SRAM loads at 200–217, CAS at 209,
RDC at 210. Rank 1 changes slots 204, 208, 209, 210 and 212.
No short diagnostic. Pattern MRs 33/34/31/32 = 3c/5a/00/00.

All four WrLvl units locked on shot 5. Final values A0 0202/021a,
B0 022a/020a, A1 0200/021a, B1 022a/020a. A1 dbyte 0 changed from
023e in r103. RxEn f/f at 18 passes, status 0.

Tags 372/376 (R0) and 373/377 (R1) show 64 taps each on 4e at
0..126 step 2. Every launch took 28 polls and 723 RTC ticks.
All four dbytes on both ranks reported 01ff received and 01ff failed
at every tap. No valid lane observed. This only tests the outer sweep.
Intentional diagnostic stop after R1, major ff, SPL -110. No PMU1
validation or memory test.
