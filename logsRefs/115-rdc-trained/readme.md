<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 115 — Pattern 4 after RxEn convergence

2026-12-15, cold FDL, FT232, PMU0. Base 114 plus grid.patch.
R0 0451/0477/0471/044f and R1 0457/0477/0473/0451 match AN4.
All units locked in 15 passes. Spreads 40/38.
All 65536 lane measurements were complete. No Vref or delay readback
mismatch. Every missing mask was ff. Minima matched 105 on both ranks
at every Vref (510/512/510/510 rising, 469/504/469/469 falling).
No passing sample. Diagnostic exit, SPL -110. No 2D or memory test.
