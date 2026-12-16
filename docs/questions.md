<!-- SPDX-License-Identifier: GPL-2.0-or-later -->
# Questions for the specification team (docsClean)

Open questions from the clean team, raised by experiments on the K3 board.
Each question asks for **interface facts** (register indices, values, order,
timing, conditions, data formats) — never for vendor code. Answers should go
into `docsClean/` as usual; the clean team then verifies them on the board
and cites them.

This file keeps **only the questions still open**. Answered questions
(Q1–Q7, F, G, H, J, K, L, M, N, O, P, R, S, T, U, V, W, X, Y, Z, AA1,
AB1–AB4, AC1–AC6, AD1–AD4, AE1, AE2, AF1–AF5, AG1–AG4, AH1, AH2, AI1, AI2, AJ1, AN1–AN21, R1 with the 4800 MT/s envelope) are in
`docsClean/` and in the git history of this file (last full version:
`git show 983586a:docs/questions.md`). docsClean was last read at
`96e2ec1` (2026-12-16).

Notation: PHY CSR indices are host DPHY word indices (ARC address
`0x90000000 + 2*index`); `0x01<d><l><off>` is dbyte `d`, lane `l`, offset
`off` of group `0x01`. "DevInit" is `SequenceCtrl[0]`. Experiments are
`logsRefs/NNN-*/readme.md`.

## AN22 — MR1 versus MR10 in the cold FSP switch

[128/r187](../logsRefs/128-an21-snapshot/readme.md) read 020015=0
immediately before Pattern 4. Chapter 07 gives MR1=b0 (offset 5a),
MR10=58 (66), MR20=02. AN17/21 assume MR1=58. Which offset and bit
feed 020015[0]? Please confirm the actual MR1 operand and 020015
readbacks after FSP switching and before the first RDC on the same boot.

[129/r188](../logsRefs/129-fsp-inputs/readme.md) confirmed the message-block
inputs b0/58/02 on PMU0. The calculated value and the post-switch and
pre-RDC readbacks were all zero. Is the expected value of 1 specific to
a different memory profile?
