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
`5abb35f` (2026-12-14).

Notation: PHY CSR indices are host DPHY word indices (ARC address
`0x90000000 + 2*index`); `0x01<d><l><off>` is dbyte `d`, lane `l`, offset
`off` of group `0x01`. "DevInit" is `SequenceCtrl[0]`. Experiments are
`logsRefs/NNN-*/readme.md`.

## AL1 — WrLvl final delays and RdDQS handoff

[053/r103](../logsRefs/053-wrlvl-lock/readme.md) obtained the falling
edge on all eight active dbyte/rank pairs on PMU0, shot 5. Final delays
after subtracting 0x20 were 0200–023e, below the E1 range 0258–0280.
The R0 18-slot RDC probe received 01ff with failure mask 01ff throughout.

At 6400 MT/s, what are the observed delay values immediately at lock,
after the subtraction and at RxEn entry? Are there any further delay
adjustments before the first RDC trigger or before envelope capture?

[054/r104](../logsRefs/054-rdc-both-ranks/readme.md) repeated lock at
shot 5. A1 dbyte 0 finished at 0200 vs 023e in r103. Both 18-slot RDC
sweeps (4e only) reported 01ff received and 01ff failed at all 64 taps.
What are the expected initial 10..13 values at the first 1D RDC launch?

[055/r105](../logsRefs/055-rdc-inner/readme.md) read 0110 in both
inner words on lane 0 of each dbyte. With 4e/4f fixed at 0035, writing
0100..017f gave no passing lanes. How is the 0..127 candidate encoded
in 10/12 or 11/13, and should both words advance together?

[056/r106](../logsRefs/056-rdc-grid/readme.md) verified all 36,864
inner CSR reads across a 16×16 grid per rank. No lane passed. With
4e/4f moving together, b7 ranged from 434 to 548 across both ranks.
Which pattern generator readbacks and MR values should coincide at
the first 18-slot launch for the default pattern?
