<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 050 — First WrLvl Part B comparator sample

2026-12-14, r100, PMU0, cold FDL, FT232, two ranks, 6400 MT/s, 0x100f.
Base 048 plus comparator.patch. Read lane 0 after loading the 376 slots,
then immediately after first completion before sticky clear. Transmit
after each unit's sweep. Tags 3e0–3 before and 3e4–7 after, low bits
A0/A1/B0/B1. First field is dbyte index, followed by the columns below.

| Sample | b5 | b9 | ba | be | bf | b7 | b8 | bc | bd |
|---|---|---|---|---|---|---|---|---|---|
| Active before | 1 | ffff | ffff | 0 | 0 | 0 | 0 | 0 | 0 |
| Active after | 1 | ffff | ffff | 0 | 0 | 10 | 0 | 0 | 0 |
| Inactive both | 0 | ffff | ffff | 0 | 0 | 0 | 0 | 0 | 0 |

Hex. Active lane-0 b7/b8 stayed 10/0 for all 44 unit-steps (tags
3b0–3). No falling edge. The sampled enable state matches the intended
channel. The interpretation of bc/bd in this mode remains open.
Part A differentiated on all units. WrLvl status 3, RxEn f/f status 0.
R0 RDC polls 235/18/28, no valid eye. Diagnostic exit ff, SPL -110.
