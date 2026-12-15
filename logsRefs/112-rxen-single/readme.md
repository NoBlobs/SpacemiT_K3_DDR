<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 112 — Separate Phase 1 launches

2026-12-15, cold FDL, FT232, PMU0. Base 111 plus single.patch.
After 97 individual shots the active aa values were 0819/0831/0831/080b
on R0 and 081f/0837/082f/080f on R1, within six fine steps of AN11.
The post-step burst decremented all eight active trackers by one.
All four units completed Phase 2 in 15 passes versus 17/14 on r165.
Phase 3 still used automatic repeat. Commits were 0417/04b1/042f/040b
and 041d/04b7/042f/040f. All 768 main-lane RDC pairs matched r165.
Diagnostic exit, SPL -110. Separate launches also change inter-burst timing.
