<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 092 — Defer RxEn logging until commit

2026-12-15, r144, PMU0, cold FDL, FT232. Base 091 plus quiet.patch.
No direct-write mismatch records. Both ranks entered phase 2 at
1002/0400 on A and 0c3e/1002 on B. A took 18 passes, B took 15.
Commits 0421/04e1/045f/0421 and all 768 main-lane RDC pairs matched
091. Suppressing successful load messages and deferring gate logs
had no observable effect here. Stage 3 diagnostic exit ff, SPL -110.
No PMU1 or memory test.
