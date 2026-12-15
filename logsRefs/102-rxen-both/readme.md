<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 102 — Entry a3 and 0f together during RxEn

2026-12-15, r154, PMU0, cold FDL, FT232. Base 099 plus both.patch.
All 16 RxEn records (3e6) showed alternating a3 0b33/0b3f and 0f 1086.
Tag 410 showed 0000/000c and 1006 again before RdDQS.
The four 380/381 records and all 768 main-lane RDC pairs matched
r151, r152 and r153. RdDQS used the same settings in all four runs.
No read window. Diagnostic stop at RdDQS, SPL -110. No PMU1 or memory test.
