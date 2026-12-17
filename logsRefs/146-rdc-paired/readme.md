<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 146 — Pair FIFO and comparator observations on each RDC pattern

2026-12-17, FDL, PMU0, r205, base 53379c9 plus diagnostic.patch
(includes r203–204), docsClean e163c3e. Both ranks completed before the
intentional bit 3 stop (SPL -110). No eye scan ran. Additional native
assertions after staging checked capture mode and reference selection.

After each pair from 145, disable FIFO capture, wait 20 DFI clocks,
clear 020041 and run 16 rising-edge RDC launches per PG reference
without intervening MRWs. Restore Pattern 4 and FIFO mode. These are
successive bursts, not simultaneous measurements. Tags 4ba/4bb select
R0/R1. The first word packs shot above dbyte. Shots 2/3, 4/5, 6/7 and
8/9 correspond to 00, ff, 00 and Pattern 4. Even shots use PG 0000,
odd shots ffff. Each lane word packs b7 above b8.

All 26624 FIFO bytes were present. All 4096 primary RDC bytes matched
145. MR14 toggled and restored on both channels and ranks. All 576
counter pairs including lane 8 summed to 1024. Across DQ lanes 0–7,
248/256 reference pairs swapped exactly. Both constant patterns gave
0/1024 then 1024/0 everywhere. Only Pattern 4 on D1 lanes 1,3,5,7
of both ranks gave 386/638 then 528/496. These counts are not exact
complements. The lane indices coincide with the set bits of aa seen
at D1 position 7 on the second Pattern 4 capture. Verify lane mapping
before attributing this to MR31/32. Hold MR33/34 fixed and vary only
the inversion mask, then restore Pattern 4.
