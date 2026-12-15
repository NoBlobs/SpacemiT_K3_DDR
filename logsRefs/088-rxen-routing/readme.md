<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 088 — RxEn phase 1 routing and detector readbacks

2026-12-15, r140, PMU0, cold FDL, FT232. Base 087 plus routing.patch.
Use 10-word 3d1 records after the first 7-word 3d0 unit marker.
An earlier WrLvl record also uses 3d1. For all 16 unit/dbyte snapshots
2002a/37/41 = 1/041c/1 and a7/b1/b9/ba = 0200/0182/1/1 before
97 bursts. Both ranks took 18 passes on A and 15 on B. Commits
0421/04e1/045f/0421 and all 768 main-lane RDC pairs matched 087.
Stage 3 diagnostic exit ff, SPL -110. No PMU1 or memory test.
