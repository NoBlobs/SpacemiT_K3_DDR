<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 081 — RxEn phase 2 trace

2026-12-15, r133, PMU0, cold FDL, FT232. Base 080 plus trace.patch.
Decode only 10-word 3b0/3b1 records (6-word records are WrLvl).
Fields are pass index / completion mask, four aa before software
increments, then four b7/b8 pairs. UART output deferred until commit.

| Rank | Phase 1 aa after 97 bursts | Phase 2 lock pass (1-based) | Commit |
|---|---|---|---|
| 0 | 0c21/001f/0c1f/0c21 | 14/18/15/14 | 0421/04e1/045f/0421 |
| 1 | 0c1f/001f/0c1f/0c21 | 15/18/15/14 | 045d/04e1/045f/0421 |

Dbyte 1 already differs after the first phase 1 launch. Both ranks
show 0400 at phase 2 entry, 4800 on completion and 5421 after phase 3.
R1 dbyte 0 changed versus 080, so do not assume repeatability.
All 768 main-lane RDC pairs matched 080. Stage 3 diagnostic exit ff,
SPL -110. No PMU1 or memory test.
