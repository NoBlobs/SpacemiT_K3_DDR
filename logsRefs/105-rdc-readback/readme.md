<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 105 — Per-lane delay and Vref readback

2026-12-15, cold FDL, FT232, PMU0. Base 104 plus readback.patch.
Tags 428–42b report row, Vref mismatches, delay mismatches, b7
changes vs tap 0 and changes at tap 64 vs row 0 (bit 8*d + lane).
All 512 Vref and 65536 delay reads matched. All counts were complete.
Tap change mask ffffaaff in 15 rows, ffffffff in the first R0 rising
row. At tap 64 only D1 falling lanes 1, 5 and 7 varied across Vrefs
(union of masks). This comparison does not exclude temporal noise.
Both ranks retained 0421/04e1/045f/0421. Minima matched r157 and
all 16 missing masks were ff. Diagnostic exit, SPL -110.
