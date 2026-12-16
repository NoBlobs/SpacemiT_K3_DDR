<!-- SPDX-License-Identifier: GPL-2.0-or-later -->
# Questions for the specification team (docsClean)

Open questions from the clean team, raised by experiments on the K3 board.
Each question asks for **interface facts** (register indices, values, order,
timing, conditions, data formats) — never for vendor code. Answers should go
into `docsClean/` as usual; the clean team then verifies them on the board
and cites them.

This file keeps **only the questions still open**. Answered questions
(Q1–Q7, F, G, H, J, K, L, M, N, O, P, R, S, T, U, V, W, X, Y, Z, AA1,
AB1–AB4, AC1–AC6, AD1–AD4, AE1, AE2, AF1–AF5, AG1–AG4, AH1, AH2, AI1, AI2, AJ1, AN1–AN20, R1 with the 4800 MT/s envelope) are in
`docsClean/` and in the git history of this file (last full version:
`git show 983586a:docs/questions.md`). docsClean was last read at
`59204c3` (2026-12-16).

Notation: PHY CSR indices are host DPHY word indices (ARC address
`0x90000000 + 2*index`); `0x01<d><l><off>` is dbyte `d`, lane `l`, offset
`off` of group `0x01`. "DevInit" is `SequenceCtrl[0]`. Experiments are
`logsRefs/NNN-*/readme.md`.

## AN21 — First Pattern 4 comparison after AN17

[126/r185](../logsRefs/126-cold-an17/readme.md) completed both FSP
launches and all RxEn units. R0 rising minima remained 510/512/510/510
over four Vref rows with valid beat counts. What are the expected
readbacks of 0x020015, 0x01&lt;d&gt;00b, 0x01&lt;d&gt;005, the data routing and the
pattern generator immediately before the first slot-200 launch? Which
values or transitions distinguish a working RDC data path from a valid
beat count with no pattern response?
