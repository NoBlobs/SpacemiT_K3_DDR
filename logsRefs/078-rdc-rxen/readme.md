<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 078 — RxEn settings at RDC boundaries

2026-12-15, r130, PMU0, cold FDL, FT232. Base 077 plus rxen.patch.
Tags 3a0/3a1 before and 3a2/3a3 after the first RDC of each block
report shot/dbyte, 20, 21, aa, 56, a7, b0, b1, b3, b4.

All 48 snapshots matched the RxEn commits for both ranks. In dbyte
order 20 and 21 read 0421/04e1/045f/0421, aa read 4821/5421/4c1f/4821.
Controls were 1/0/34/1/1/1 throughout. Stable readbacks do not prove
the gate is centered. All 768 main-lane post-launch pairs matched 077.
Stage 3 diagnostic exit ff, SPL -110. No PMU1 or memory test.
