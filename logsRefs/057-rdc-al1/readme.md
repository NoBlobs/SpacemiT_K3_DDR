<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 057 — Pattern 4 and linear inner sweep

2026-12-14, r107, PMU0, cold FDL, FT232, two ranks, 6400 MT/s, 0x100f.
Base 2a949e1 plus al1.patch, docsClean ba7246f. Applied Pattern 4
(a536/5ac9), MR20/33/34/31 then MR32/46, and packed linear candidates
skipping bit 6. Same 16×16 sample indices as 056. Normal half-window 64.
WrLvl locked on shot 5, RxEn f/f in 18 passes on both ranks.

Tags 360/361: dbyte, k, dk, d5, linear start. Both ranks read k=2,
dk=40/43/41/42, d5=43/44/44/43, start=9e/a0/9e/a0 (hex).
Tags 362/363: 070011, 070060..65, 0700d6/d7, packed 070024/070124.
Both 070062 and 070064 returned 007f despite broadcast ffff.
Sampled patterns a536/5ac9 and d6/d7 zero matched AL1.

All 36,864 inner reads matched. Both ranks returned 28 polls, 01ff
received and 01ff failed throughout. Per-lane b7 extrema 248–555,
b8 469–776 on each rank. No pass. Several changes were combined.
Deliberate diagnostic stop, major ff, SPL -110. No PMU1 or memory test.
