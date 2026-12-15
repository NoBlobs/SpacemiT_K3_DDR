<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 067 — RDC repeat scaling

2026-12-14, r119, PMU0, cold FDL, FT232. Base 066 plus repeat.patch.
Tags 356/357 log shot, MB-derived repeat (0f) and requested repeat.
Each eight-shot mask block uses 0f then 07 for four shots each.

| 20027 | Polls | Both edges b7+b8 | Either single edge b7+b8 |
|---|---|---|---|
| 0f | 28 | 2048 | 1024 |
| 07 | 15 | 1024 | 512 |

All 2304 lane samples agree with 64 × (repeat + 1) per enabled edge
for these two settings. All 64 shots had zero monitored mismatches.
No b7 zero. All bd = 01ff. R0 shot 20 dbyte 0 lane 0 had bc = 01aa
with b7/b8 = 277/235, contradicting the proposed bc rule again.
Stage 3 diagnostic exit ff, SPL -110. No PMU1 or memory test.
