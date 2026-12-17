<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 143 — Dummy MR8 after RDC

2026-12-16, FDL, PMU0, r202, base d02d72d plus diagnostic.patch
(includes r199–201), docsClean 7d6ad38. Both ranks completed before
the intentional bit 3 stop (SPL -110). No eye scan ran.

Same sequence as 142 with one extra MR8 (decimal tag 38) immediately
before tag 29 after Pattern 4. All 33792 bytes were present.
Primary position 32 on D0 and D2 of both ranks gave 00 on tag 38
then 19 on tag 29. At positions 30–36, tag 29 was 19 throughout
except R1 D0 where only positions 30–32 returned 19. A dummy read
recovered the nominal ID in this boot. A delay-only control is needed
to distinguish elapsed time from the effect of another MRR.

MR16 returned 45 at position 32 in 23/24 lower-byte samples. R1 D0
tag 25 returned 00 before RDC and tag 26 recovered 45. MR20 after
RDC returned 43 on R0 D0 and 00 elsewhere at 32. None of 448 lower-byte
MR20 samples in the AN26 window returned 02. All 4096 primary RDC bytes
matched 142. This test does not establish high-speed MRW acceptance.
