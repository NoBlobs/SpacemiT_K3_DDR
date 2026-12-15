<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 095 — RxEn tracker checkpoints

2026-12-15, r147, PMU0, cold FDL, FT232. Base 094 plus track.patch.
PG zero. Seven-word 3e3 records give unit, cumulative bursts and aa.
Both ranks produced identical phase 1 checkpoints on active dbytes.

| Bursts | D0 | D1 | D2 | D3 |
|---|---|---|---|---|
| 1 | 0801 | 043f | 043f | 0801 |
| 2 | 0802 | 043e | 043e | 0802 |
| 8 | 0808 | 0438 | 0802 | 0808 |
| 16 | 0810 | 0430 | 0808 | 0810 |
| 32 | 0820 | 0422 | 0816 | 081e |
| 64 | 083e | 0404 | 0834 | 083c |
| 97 | 0c1d | 0025 | 0c15 | 0c1b |

The split changed endpoints relative to 094 and the two-burst D2
sample relative to 085. R1 D2 met the three-zero rule on phase 2
pass index 8 (b7/b8 = 0/8 on indices 6–8), committing 02d5 versus
0455 on R0. Remaining commits 041d/04e7/041b on D0/D1/D3.
All 768 main-lane RDC pairs matched 094. Diagnostic exit ff, SPL -110.
No PMU1 or memory test.
