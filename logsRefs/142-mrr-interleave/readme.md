<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 142 — Interleaved configuration reads around RDC

2026-12-16, FDL, PMU0, r201, base d02d72d plus diagnostic.patch,
docsClean 7d6ad38. The patch includes r199–200. The host test was
subsequently extended to check both read sequences. Both ranks completed
before the intentional bit 3 stop (SPL -110). No eye scan ran.

Tags 4–9 and 12–19 follow 140. Decimal tags 20–28 precede the RDC
series and 29–37 follow it. All 32768 bytes were captured.
Primary position 32, hex bytes, decimal MR numbers:

| Rank / dbyte | Series | MR8 | MR16 | MR20 | MR8 | MR20 | MR16 | MR16 | MR20 | MR20 |
|---|---|---|---|---|---|---|---|---|---|---|
| R0 D0 | before | 19 | 45 | c3 | 19 | 43 | 45 | 45 | 43 | 43 |
| R0 D0 | after  | 00 | 45 | 43 | 19 | 43 | 45 | 45 | 43 | 43 |
| R0 D2 | before | 19 | 45 | 00 | 19 | 00 | 45 | 45 | 00 | 00 |
| R0 D2 | after  | 00 | 45 | 00 | 19 | 00 | 45 | 45 | 00 | 00 |
| R1 D0 | before | 19 | 45 | 83 | 19 | 00 | 45 | 45 | 00 | 00 |
| R1 D0 | after  | 00 | 45 | 00 | 19 | 00 | 45 | 45 | 00 | 00 |
| R1 D2 | before | 19 | 45 | 00 | 19 | 00 | 45 | 45 | 00 | 00 |
| R1 D2 | after  | 00 | 45 | 00 | 19 | 00 | 45 | 45 | 00 | 00 |

The first post-RDC zero moved from MR16 in 141 to MR8 here. All
24 MR16 samples returned 45. MR20 never yielded 02 across 448 lower
byte samples in the AN26 window. Its variability persists after a
preceding MR8, MR16 or MR20. MRW acceptance remains unresolved.
Primary RDC matched 141, including aa only on tag 19 D1 position 7
on each rank. Next repeat MR8 immediately after RDC before interpreting
configuration reads. Confirm MR20 read semantics with AN27.
