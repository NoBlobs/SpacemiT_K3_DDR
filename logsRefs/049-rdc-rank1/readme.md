<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 049 — Rank-one short RDC and slot 210

2026-12-14, r99, cold FDL, FT232, PMU0, 6400 MT/s, two ranks, 0x100f.
Same as 048 plus rank1.patch, removed after the test. Rank 1 was the
first and only RDC target. Both sweeps used slots 200–209 with the same
short commands. Only the second followed a verified zero write at 210.
No 18-slot sequence was loaded.

| Tags | Polls | RTC ticks | Received | Fail mask |
|---|---:|---:|---|---|
| 370/374 original residue | 188 | 4243 | 0 | 1ff |
| 371/375 cleared | 18 | 503 | 0 | 0 |

All 64 taps per sweep, all four dbytes. Clearing 210 reproduced the
timing effect seen on R0 in 043. Both sweeps lacked reception, so the
second zero fail mask cannot identify a passing tap. The rank-one
18-slot payload is still needed.

WrLvl Part A differentiated on all four units, Part B lock masks zero.
RxEn f/f after 16 passes each, stage 2 status zero. Diagnostic stage 3
stopped deliberately, major ff, SPL -110. No memory test.
