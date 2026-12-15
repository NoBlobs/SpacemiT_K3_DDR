<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 080 — AN4 timing for the five RDC setup MRWs

2026-12-15, r132, PMU0, cold FDL, FT232. Base 078 plus tmrw.patch.
The proposed gate sweep was replaced before staging. Use 7b00/0400
for each of the five RDC setup NOP pairs per docsClean cf99c71.
RxEn and other MRW generators unchanged. Tests cover normal and
constant patterns on both ranks.

All six 152-halfword checks passed. All 24 RDC launches took 28 polls
with zero PG mismatches. All 768 main-lane counter pairs summed to
2048 and matched 078 exactly. RxEn commits remained 0421/04e1/045f/0421
on both ranks. Correcting RDC setup timing alone did not recover
the expected response. Stage 3 diagnostic exit ff, SPL -110.
No PMU1 or memory test.
