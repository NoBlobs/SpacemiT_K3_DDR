<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 091 — Direct writes throughout RxEn

2026-12-15, r143, PMU0, cold FDL, FT232. Base 090 plus direct.patch.
Five-word 3e1 and six-word 3e0 records verified 12/20/34/36 slots
on each of A0/B0/A1/B1. All 1632 halfwords matched without fallback.
2002a and 20041 read 1 on all eight MRW checks. Both ranks took
18 passes on A and 15 on B. Commits 0421/04e1/045f/0421 and all
768 main-lane RDC pairs matched 090. Stage 3 diagnostic exit ff,
SPL -110. No PMU1 or memory test.
