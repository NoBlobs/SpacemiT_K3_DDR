<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 083 — RxEn phase 1 split after one burst

2026-12-15, r135, PMU0, cold FDL, FT232. Base 082 plus first.patch.
Split 97 bursts into 1 + 96 without a clear or fine step between.
Six-word tags 3c2/3c3 index 4 capture the first burst. Both ranks
had identical aa snapshots in dbyte order.

| Point | D0 | D1 | D2 | D3 |
|---|---|---|---|---|
| Initial | 0800 | 0800 | 0800 | 0800 |
| First burst | 0801 | 043f | 043f | 0801 |
| Total 97 | 0c21 | 001f | 0c1d | 0c21 |
| RxEn commit | 0421 | 04e1 | 045d | 0421 |

D1 and D2 took the same first step. D1 ended as in 082, but D2
changed on both ranks and D0 changed on R1. The split may affect
tracking. All 768 main-lane RDC pairs matched 082. Stage 3 diagnostic
exit ff, SPL -110. No PMU1 or memory test.
