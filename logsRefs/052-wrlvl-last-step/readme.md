<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 052 — No coarse increment after the last Part B launch

2026-12-14, r102, PMU0, cold FDL, FT232, two ranks, 6400 MT/s, 0x100f.
Base 051 plus last-step.patch. Keep the 11 shots and final subtraction
of 0x20. Advance by 0x80 only if another shot can run.

| Rank | Last shot, dbytes 0–3 | Final WrLvl | RxEn |
|---|---|---|---|
| 0 | 0522 053a 054a 052a | 0502 051a 052a 050a | 0421 04e1 045f 0421 |
| 1 | 0520 053a 054c 052a | 0500 051a 052c 050a | 0421 04e1 045f 0421 |

All 88 pre-launch readbacks matched. Every final value equals the last
shot minus 0x20. In r101 dbytes 0,1,3 got an extra 0x80 before subtraction.
RxEn on those dbytes increased by 0x80 relative to r101 on both ranks.
Dbyte 2 already reached the coarse limit and its RxEn stayed unchanged.
This is a two-boot comparison, not evidence of a valid calibration.

Active b7/b8 remained 10/0 across 44 shots. No lock, WrLvl status 3.
RxEn masks f/f after 18 passes vs 16 in r101. RDC polls 188/18/28.
No valid window. Diagnostic exit ff, SPL -110. No memory test.
