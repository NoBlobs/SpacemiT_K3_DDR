<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 084 — RxEn phase 1 split after 32 bursts

2026-12-15, r136, PMU0, cold FDL, FT232. Base 083 plus split.patch.
32 + 65 bursts. Both ranks gave identical results in dbyte order.

| Point | D0 | D1 | D2 | D3 |
|---|---|---|---|---|
| After 32 bursts | 0820 | 0420 | 081e | 0820 |
| Total 97 | 0c1f | 0021 | 0c1d | 0c1f |
| RxEn commit | 041f | 04e3 | 045d | 041f |

At 32 bursts D1 and D2 were at linear positions 96 and 158 against
128 initially. The 62-step difference is consistent with opposite
directions after the first step seen in 083. Separate boots and split
points may affect tracking. All 768 main-lane RDC pairs matched 083.
Stage 3 diagnostic exit ff, SPL -110. No PMU1 or memory test.
