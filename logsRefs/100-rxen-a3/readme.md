<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 100 — Restore entry a3 during RxEn

2026-12-15, r152, PMU0, cold FDL, FT232. Base 099 plus a3.patch.
Tag 3e6 confirmed 0b33/0b3f on alternating dbytes during RxEn.
Tag 410 confirmed 0000/000c again before RdDQS.
Both ranks retained A/B pass counts 18/15 and active commits
0421/04e1/045f/0421. All 768 main-lane RDC pairs matched r151.
Changing a3 only during RxEn did not open a read window.
Diagnostic stop at RdDQS, SPL -110. No PMU1 or memory test.
