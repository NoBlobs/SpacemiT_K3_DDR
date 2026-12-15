<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 109 — Repeat the per-edge constant-pattern control

2026-12-15, cold FDL, FT232, PMU0. Base 108 plus control.patch.
WrLvl 0200/01d8/01ea/020a (D2 R1 01ec). RxEn remained
0421/04a1/0423/0421 with 17/14 passes on both ranks.
All 768 main-lane b7/b8 pairs totaled 1024. Compared with 103,
760 pairs matched exactly. Only D1 R0 shot 0 differed (b7 222 vs 163
on all eight lanes). D1 settled to 0/1024 and D0/2/3 to 771/253
for zero/ones PG references, independent of MR33/34 ff, 00, ff.
No pattern tracking demonstrated. This test cannot distinguish a failed
MRW from a capture issue. Diagnostic exit, SPL -110.
