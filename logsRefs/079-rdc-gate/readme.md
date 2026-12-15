<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 079 — Dbyte 1 RxEn one coarse step earlier

2026-12-15, r131, PMU0, cold FDL, FT232. Base 078 plus gate.patch.
Tags 3a4/3a5 report original, requested and restored RxEn. Both
ranks gave 04e1, 04a1, 04e1. Boundary snapshots confirmed only the
active rank on dbyte 1 used the reduced value.

All 24 launches took 28 polls with zero PG mismatches. All 768
data-lane pairs summed to 2048 and matched 078 exactly. This single
offset did not change capture. Stage 3 diagnostic exit ff, SPL -110.
No PMU1 or memory test.
