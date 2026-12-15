<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 110 — Single-burst direction versus RxEn seed

2026-12-15, cold FDL, FT232, PMU0. Base 109 plus direction.patch.
Tags 440–443 give point index and two packed before/after aa pairs.
At offsets 0..120 from 0800 in steps of 8, the first +1 to -1
transition was bracketed as follows (last positive, first negative).

| Rank | D0 | D1 | D2 | D3 |
|---|---|---|---|---|
| R0 | 24–32 | 48–56 | 48–56 | 8–16 |
| R1 | 24–32 | 56–64 | 40–48 | 8–16 |

All eight trackers gave +1 on both visits to offset zero. The brackets
are compatible with the AN11 post-97 values, except D2 R1
(51 lies outside 40–48).
After seed restoration, the normal continuous run again reached
1002/0400/1002/1002 at Phase 2 entry, 17/14 passes and
0421/04a1/0423/0421 on both ranks. All 768 main-lane pairs matched
109. The probe demonstrates direction changes with explicit seeds,
not convergence under automatic repeat. Diagnostic exit, SPL -110.
