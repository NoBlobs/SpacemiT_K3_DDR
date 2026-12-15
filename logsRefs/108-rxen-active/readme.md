<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 108 — Active-only RxEn tracker adjustments

2026-12-15, cold FDL, FT232, PMU0. Base 107 plus active.patch.
Both ranks retained WrLvl 0200/01d8/01ea/020a. Inactive aa read
0800 after the fine step, after the extra burst and at Phase 2/3 exit.
The active extra burst moved D0/D2/D3 from 1001 to 1002 and D1 from
0401 to 0400. AN11 reports a decrement for all four active dbytes.
RxEn remained 0421/04a1/0423/0421, A/B 17/14 passes.

All 26 gate checks and both restores passed. All 212992 lane samples
had complete counts. All 208 missing masks were ff. Rising minima
510/512/510/510, falling 469/504/469/469 except R0 D1 falling at
506 and 507 for one offset each. Diagnostic exit, SPL -110.
