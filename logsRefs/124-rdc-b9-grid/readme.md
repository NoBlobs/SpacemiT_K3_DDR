<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 124 — Pattern 4 with b9=1 and PG enable last

2026-12-15, cold FDL, FT232, PMU0. Base 120 plus arm.patch.
All 23 cold launches completed without SRAM mismatches. RxEn locked
in 15 passes per unit. R0 0453/0479/0473/0451, R1 0459/047b/0473/0453.
R0 D1 and R1 D3 were two steps above AN4. Four 490 records confirmed
b9/ba = 1/1 and 70060/65 = 0085/01ff. All 65536 samples complete,
no tap or Vref mismatch. All missing masks ff. Rising minima
510/512/510/510 and falling 469/504/469/469 at every Vref and rank.
No passing point. Diagnostic exit, SPL -110. No 2D or memory test.
