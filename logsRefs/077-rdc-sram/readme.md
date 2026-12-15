<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 077 — Combined ACSM SRAM verification

2026-12-15, r129, PMU0, cold FDL, FT232. Base 076 plus sram.patch.
Tags 35e/35f report shot, mismatch count, first index and expected/actual.
Before each constant MRW block, slots 0–19 and 200–217 matched all
152 generated halfwords. Six checks, zero mismatches. This verifies
storage against the generator, not DRAM acceptance or command timing.

All 768 post-RDC data-lane pairs matched 076. Lane 8 differed on
dbytes 2 and 3. Both ranks reported RxEn commits 0421/04e1/045f/0421
in dbyte order. Check the applied settings at the RDC boundary next.
Stage 3 diagnostic exit ff, SPL -110. No PMU1 or memory test.
