<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 066 — RDC comparator edge masks

2026-12-14, r118, PMU0, cold FDL, FT232. Base 065 plus masks.patch.
Fixed PG and delays, no mid-run MRW. Pulse 02f0a0 after initial delays.
Tags 354/355 report shot, dbyte, lane 0 b5 and bd. Tags 352/353
retain bc and nine b7/b8 pairs. Repeat derived from MB, not logged.

| Shots per rank | b5 | b7+b8 per lane | AN1 prediction |
|---|---|---|---|
| 0–7 | 0001 | 2048 | 1024 |
| 8–15 | 2801 | 1024 | 512 |
| 16–23 | 1401 | 1024 | 512 |
| 24–31 | 0001 | 2048 | 1024 |

All 576 observations per row agreed across both ranks. No b7 zero.
All bc and bd masks 01ff. All 64 launches took 28 polls, no monitored
readback mismatches. Stage 3 diagnostic exit ff, SPL -110. No PMU1
or memory test. Tags 378/379 in r114–r117 show initial b5 = 1401
throughout, so their 1024 totals are consistent with a single edge.
Next compare explicit 20027 values 0f and 07 within each mask phase.
