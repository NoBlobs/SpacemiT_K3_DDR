<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 051 — Part B delay readback

2026-12-14, r101, PMU0, cold FDL, FT232, two ranks, 6400 MT/s, 0x100f.
Base 050 plus delay.patch. Tags 3f0–3 correspond to A0/A1/B0/B1.
Each contains step, then two active dbytes in ascending order, each
requested value in the upper half and lane-0 readback in the lower half.
Reads precede each launch, transmission follows the sweep.

All 88 reads matched. Both ranks swept coarse 0,2,...,20 on dbytes
0,1,3 and 1,3,...,21 on dbyte 2. Each reached 9 or 10. All active
b7/b8 stayed 10/0 across 44 shots. This verifies the register contents
but cannot establish the physical delay or correctness of the payload.
On unlocked even steps the code increments once more after the last
shot. The final committed delay is not a measured lock.

Part A differentiated on all four units. WrLvl status 3, RxEn masks f/f
status zero. Diagnostic exit ff, SPL -110. No memtest.
