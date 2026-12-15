<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 096 — Continuous RxEn phase 1 and individual phase 2 completion

2026-12-15, r148, PMU0, cold FDL, FT232. Base 094 plus lock.patch.
Tag 3e4 reports unit, dbyte, first completion pass (one-based),
incomplete counts through completion and final delay. Both ranks
finished in 14/18/15/14 passes with zero incomplete counts and
committed 0421/04e1/045f/0421. R1 D2 did not reproduce the early
completion in 095. One boot cannot establish the cause. D1 b7/b8
remained 0/776 after 97 bursts. All 768 main-lane RDC pairs matched
094. Diagnostic exit ff, SPL -110. No PMU1 or memory test.
