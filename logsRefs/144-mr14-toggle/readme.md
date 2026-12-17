<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 144 — Reversible MR14 write at 6400 MT/s

2026-12-17, FDL, PMU0, r203, base 53379c9 plus diagnostic.patch,
docsClean e163c3e (AN27). Both ranks completed before the intentional
bit 3 diagnostic stop (SPL -110). No eye scan ran. Host tests were
extended after staging to check the MRW operands, timing words, rank
flags and suppression of writes on an unexpected baseline.

All 26624 bytes were present. Tags 4–9 and 12–19 follow 140. Values
below are hex at primary position 32 on D0/D2 of R0 and R1.

| Decimal tags | Operation | Result |
|---|---|---|
| 40–41 | MR16 before RDC | 45 twice on all four |
| 42–43 | MR14 baseline | 28 twice on all four |
| 44–45 | MR14 after single-rank write | 29 twice on all four |
| 46–47 | MR14 after restoration | 28 twice on all four |
| 48–49 | MR8 after RDC | 00 then 19 on all four |
| 50 | MR16 after RDC | 45 except R1 D0, 00 at 32 and 45 at 34–36 |
| 51 | MR14 after RDC | 28 on all four |

Each isolated MR14 write used 020042/44 = 0, 7b00/0400 timing and a
1 µs wait. The active FSP accepts these isolated writes. AN27 supersedes
AN26 on MR20 readability and confirms the need for a priming MRR.

All 4096 primary RDC bytes matched 143. MR14 success does not establish
that the five-MRW batch programs the write-only pattern registers.
Compare isolated MR33/34 launches with the batch, keeping MR31/32 zero,
the FIFO procedure and PG identical. Restore Pattern 4 afterwards.
