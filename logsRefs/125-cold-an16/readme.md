<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 125 — Cold initialization through AN16

2026-12-15, cold FDL, FT232, PMU0. Base 124 plus an16.patch.
r182 staging failed. r183 used the AN16 MR3 pair and per-unit MR
indexing. The FSP delay is provisionally 4 us from quickboot.
All 24 launches completed without SRAM mismatches. Tags 480–486
and 488 had 14/14/12/22/14/148/12/12 slots respectively.
RxEn R0 0453/0479/0471/0451 and R1 0459/0477/0473/0451, 15 passes
per unit. R0 D1 was two steps above AN4. All dbytes inherited b9/ba
1/1. All 65536 samples complete. No passing point. Minima matched
r180 at every Vref and rank. Diagnostic exit, SPL -110.
