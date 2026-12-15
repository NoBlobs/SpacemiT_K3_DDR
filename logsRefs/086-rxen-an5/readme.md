<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 086 — AN5 RxEn MRW setup

2026-12-15, r138, PMU0, cold FDL, FT232. Base 082 plus an5.patch.
97 continuous bursts. Temporary MR10/18/46 with r=16 and stop 11,
pattern MR20/33/34/31/32 with r=15 and stop 19, both CS 3 before
the rank loop. Both ranks gave aa 0c21/001f/0c1f/0c21 after 97,
1002/0400/0c3e/1002 on phase 2 entry, 18 passes and commits
0421/04e1/045f/0421. R1 dbyte 0 differed from 082 (045d).
All 768 main-lane RDC pairs matched 082. Stage 3 diagnostic exit ff,
SPL -110. No PMU1 or memory test.
