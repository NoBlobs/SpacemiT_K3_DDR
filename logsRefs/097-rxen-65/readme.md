<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 097 — 65 uninterrupted phase 1 bursts

2026-12-15, r149, PMU0, cold FDL, FT232. Base 096 plus short.patch.
Both ranks showed aa 0c01/003f/083f/0c01 after 65 bursts. D1 moved
from linear 128 to 63, with b7/b8 = 0/520. Phase 2 completed in
14/18/16/14 passes without incomplete counts. Final delays were
0403/04ff/047f/0403 on both ranks. All 768 main-lane RDC pairs
matched 096. Diagnostic exit ff, SPL -110. No PMU1 or memory test.
