<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 090 — Direct RxEn phase 1 SRAM writes

2026-12-15, r142, PMU0, cold FDL, FT232. Base 089 plus direct.patch.
Tag 3e0 reports CS, slots, mismatches, first index and expected/actual.
All four 34-slot loads matched all 136 halfwords each without fallback.
MRW and phase 2 still switched the access gate. Both ranks took 18
passes on A and 15 on B. Commits 0421/04e1/045f/0421 and all 768
main-lane RDC pairs matched 089. Stage 3 diagnostic exit ff, SPL -110.
No PMU1 or memory test.
