<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 082 — RxEn phase 1 boundaries

2026-12-15, r134, PMU0, cold FDL, FT232. Base 081 plus sync.patch.
Use 6-word tags 3c2/3c3 for phase 1 (exclude 5-word WrLvl messages),
390/391 for the first launch result and 10-word 3c0/3c1 for phase 2.

| aa snapshot | R0 dbytes 0/1/2/3 | R1 dbytes 0/1/2/3 |
|---|---|---|
| Initialization and pre-launch | 0800/0800/0800/0800 | 0800/0800/0800/0800 |
| After 97 bursts | 0c21/001f/0c1f/0c21 | 0c1f/001f/0c1f/0c21 |
| After fine step | 1001/003f/0c3f/1001 | 0c3f/003f/0c3f/1001 |
| After single burst | 1002/0400/0c3e/1002 | 0c3e/0400/0c3e/1002 |

Dbyte 1 diverged during the initial 97 bursts, before the software step.
All 768 main-lane RDC pairs matched 081. Stage 3 diagnostic exit ff,
SPL -110. No PMU1 or memory test.
