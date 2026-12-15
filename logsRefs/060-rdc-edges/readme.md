<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 060 — Separate 4e and 4f sweeps

2026-12-14, r112, PMU0, cold FDL, FT232, 6400 MT/s, 0x100f.
Base 059 plus edges.patch. For each rank, sweep 4e then 4f from
32 to 92 step 4, restoring the other edge to its per-lane seed.
Inner offsets 26 through 48 step 2. Tags 37c/d give dbyte/lane,
b7 min/max, b8 min/max and first minimum coordinate. Bit 15 selects
4f, bits 14:8 give the outer tap, bits 7:0 the inner offset.

WrLvl locked on shot 5, RxEn f/f. All 55296 inner reads matched.
Each of 768 shots took 28 polls, received mask 01ff on all dbytes.
No lane passed. Each rank and edge showed b7 extrema 469–599.
The first minimum for dbyte 0 lane 1 was at outer 32, offset 26,
but b7 only varied from 469 to 470 there across each sweep.
32/36 lanes on R0 and 36/36 on R1 had identical b7/b8 extrema
across edges. No independent readback of 4e/4f in this run.
Diagnostic stop after R1, SPL -110. No PMU1 or memory test.
