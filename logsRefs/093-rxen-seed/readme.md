<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 093 — RxEn seed sensitivity

2026-12-15, r145, PMU0, cold FDL, FT232. Base 092 plus seed.patch.
Initial aa = 0820 verified on all four units. Both ranks had active
dbyte values 0c3f/003f/0c3f/0c3f after 97 bursts, then
101e/0420/101e/101e on phase 2 entry. A took 18 passes and B 15.
Commits 03ff/04ff/047d/03ff increased the spread from 192 to 256
steps. All 768 main-lane RDC pairs matched 092. Reject the seed
change. Stage 3 diagnostic exit ff, SPL -110. No PMU1 or memory test.
