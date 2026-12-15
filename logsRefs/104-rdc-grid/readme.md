<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 104 — Pattern 4 per-edge grid after AN10

2026-12-15, cold FDL, FT232, PMU0. Base 103 plus grid.patch.
r157 used 128 packed taps from linear bases 159/160/159/160,
Vref offsets -8/0/+8/+16 from each lane seed, two edges and two ranks.
All 16 summaries (420–423) reported zero invalid counts across 2048
launches and 65536 main-lane pairs. Minimum b7 per dbyte was
510/512/510/510 rising, 469/504/469/469 falling for every Vref and rank.
All 16 lane failure masks (424–427) were ff with b5 2801/1401.
No error-free sample. Equal minima do not imply identical per-lane counts.
RxEn retained 0421/04e1/045f/0421. Diagnostic exit, SPL -110.
No 2D or memory test.
