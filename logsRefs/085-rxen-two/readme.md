<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 085 — RxEn phase 1 split after two bursts

2026-12-15, r137, PMU0, cold FDL, FT232. Base 084 plus two.patch.
Both ranks gave aa 0802/043e/0800/0802 after two bursts, then
0c21/001f/0c1d/0c21 after 97. D1 and D2 differed by two fine steps
after two bursts. Commits 0421/04e1/045d/0421. All 768 main-lane
RDC pairs matched 084. Stage 3 diagnostic exit ff, SPL -110.
No PMU1 or memory test. This run predates the AN5 firmware changes.
