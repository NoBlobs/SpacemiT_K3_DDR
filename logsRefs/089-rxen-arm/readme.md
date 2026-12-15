<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 089 — Arm RxEn before loading phase 1

2026-12-15, r141, PMU0, cold FDL, FT232. Base 088 plus arm.patch.
Write b9/ba before loading the phase 1 burst. Keep verified SRAM
writes. On both ranks, phase 2 entry was 1002/0400 on A and
0c3e/1002 on B. Lock took 18 and 15 passes respectively.
Commits 0421/04e1/045f/0421 and all 768 main-lane RDC pairs matched
088. Stage 3 diagnostic exit ff, SPL -110. No PMU1 or memory test.
