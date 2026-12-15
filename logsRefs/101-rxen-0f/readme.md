<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 101 — Restore entry 0f during RxEn

2026-12-15, r153, PMU0, cold FDL, FT232. Base 099 plus 0f.patch.
Tag 3e6 confirmed 1086 on all four dbytes during RxEn.
Tag 410 confirmed 1006 again before RdDQS.
Both ranks retained A/B pass counts 18/15 and active commits
0421/04e1/045f/0421. All 768 main-lane RDC pairs matched r151.
Changing 0f alone during RxEn did not open a read window.
Diagnostic stop at RdDQS, SPL -110. No PMU1 or memory test.
