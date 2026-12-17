<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 145 — Isolated pattern writes at 6400 MT/s

2026-12-17, FDL, PMU0, r204, base 53379c9 plus diagnostic.patch
(includes r203), docsClean e163c3e. Both ranks completed before the
intentional bit 3 diagnostic stop (SPL -110). No eye scan ran.

Same tags, MR14 control and FIFO procedure as 144. For each pattern
(00, ff, 00, Pattern 4), launch MR20, MR33, MR34, MR31 and MR32
separately on the target rank. Each four-slot launch uses the original
slot words, 7b00/0400 spacing and a 1 µs wait with 020042/44 zero.
Only the diagnostic path changes. Native tests check order and operands.

All 26624 bytes were present. D0/D2 on both ranks repeated 28→29→28
for MR14 and 00→19 for post-RDC MR8 at primary position 32. MR16 was
45 except R1 D0 tag 41 (00), with 45 on tags 40 and 50.

All 4096 primary RDC bytes matched 144 by rank, tag, dbyte and position.
Tags 12–18 were zero throughout. Tag 19 returned aa only at position 7
on D1 of both ranks. Splitting the writes and increasing spacing did
not recover polarity. This does not verify the write-only registers.
Next isolate FIFO versus comparator by pairing captures and comparator
counts on the same rank and pattern with the respective AN27 enables.
