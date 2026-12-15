<!-- SPDX-License-Identifier: GPL-2.0-or-later -->
# Questions for the specification team (docsClean)

Open questions from the clean team, raised by experiments on the K3 board.
Each question asks for **interface facts** (register indices, values, order,
timing, conditions, data formats) — never for vendor code. Answers should go
into `docsClean/` as usual; the clean team then verifies them on the board
and cites them.

This file keeps **only the questions still open**. Answered questions
(Q1–Q7, F, G, H, J, K, L, M, N, O, P, R, S, T, U, V, W, X, Y, Z, AA1,
AB1–AB4, AC1–AC6, AD1–AD4, AE1, AE2, AF1–AF5, AG1–AG4, AH1, AH2, AI1, AI2, AJ1, R1 with the 4800 MT/s envelope) are in
`docsClean/` and in the git history of this file (last full version:
`git show 983586a:docs/questions.md`). docsClean was last read at
`c30f0a0` (2026-12-15).

Notation: PHY CSR indices are host DPHY word indices (ARC address
`0x90000000 + 2*index`); `0x01<d><l><off>` is dbyte `d`, lane `l`, offset
`off` of group `0x01`. "DevInit" is `SequenceCtrl[0]`. Experiments are
`logsRefs/NNN-*/readme.md`.

## AN10 — Closing MRW SRAM access

AN9 clears 20041 before the closing three MRWs. AN8 describes direct
SRAM access with 20041 and 2002a both high. What is the reference
PMU SRAM access sequence for the closing block with 20041 low?

[098/r150](../logsRefs/098-rxen-an9/readme.md) completed all four
closing bursts without SRAM mismatches. At phase 1 entry a3 was
0000/000c/0000/000c and 0f/00/57 were 1006/0006/0000. Chapter 07
describes 1089/0001 for 0f/57 as host writes after PMU halt. Were
AN9 values sampled live before the first 97 bursts or after training?
When exactly should the PMU restore a3 and change 0f, 00 and 57?

[099/r151](../logsRefs/099-rx-stage/readme.md) observed a3 = 0b33/0b3f
and 0f = 1086 before DevInit, then 0000/000c and 1006 at all subsequent
stage boundaries through RdDQS. 00/57 were 0006/0000 throughout.
Does the reference temporarily restore a3 specifically for RxEn?

[100/r152](../logsRefs/100-rxen-a3/readme.md) restored entry a3 only
during RxEn. Both ranks retained the same commits and all 768 RDC
pairs matched r151.

[101/r153](../logsRefs/101-rxen-0f/readme.md) independently restored
0f to 1086 during RxEn with the same result as r152.

[102/r154](../logsRefs/102-rxen-both/readme.md) combined both changes
during RxEn. All four runs had identical RxEn results and RDC pairs.
