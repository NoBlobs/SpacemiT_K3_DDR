<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 099 — Receiver state at stage boundaries

2026-12-15, r151, PMU0, cold FDL, FT232. Base 098 plus stage.patch.
Tag 410 reports stage bit, dbyte, a3, 0f, 00 and 57 before launch.
Before DevInit, a3 = 0b33/0b3f/0b33/0b3f and 0f = 1086.
Before LPCA, WrLvl, RxEn and RdDQS, a3 = 0000/000c/0000/000c
and 0f = 1006. All snapshots had 00 = 0006 and 57 = 0000.
DevInit masks a3 and defers restoration to the global epilogue.
These transitions do not establish which settings are required.
RxEn commits and all 768 main-lane RDC pairs matched 098.
Diagnostic exit ff, SPL -110. No PMU1 or memory test.
