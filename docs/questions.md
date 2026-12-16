<!-- SPDX-License-Identifier: GPL-2.0-or-later -->
# Questions for the specification team (docsClean)

Open questions from the clean team, raised by experiments on the K3 board.
Each question asks for **interface facts** (register indices, values, order,
timing, conditions, data formats) — never for vendor code. Answers should go
into `docsClean/` as usual; the clean team then verifies them on the board
and cites them.

This file keeps **only the questions still open**. Answered questions
(Q1–Q7, F, G, H, J, K, L, M, N, O, P, R, S, T, U, V, W, X, Y, Z, AA1,
AB1–AB4, AC1–AC6, AD1–AD4, AE1, AE2, AF1–AF5, AG1–AG4, AH1, AH2, AI1, AI2, AJ1, AN1–AN23, R1 with the 4800 MT/s envelope) are in
`docsClean/` and in the git history of this file (last full version:
`git show 983586a:docs/questions.md`). docsClean was last read at
`885c911` (2026-12-16).

Notation: PHY CSR indices are host DPHY word indices (ARC address
`0x90000000 + 2*index`); `0x01<d><l><off>` is dbyte `d`, lane `l`, offset
`off` of group `0x01`. "DevInit" is `SequenceCtrl[0]`. Experiments are
`logsRefs/NNN-*/readme.md`.

## AN24 — FIFO capture enable and pointer semantics

[131/r190](../logsRefs/131-mrr-fifo/readme.md) found pointer 63 after
freeze for every lane and zero data even on MR5 and MR8. What raw
70/71 and 73/74 values are expected before launch, after done and
after freeze? Which clock, capture-enable and routing settings are
required for MRR? Does 072=0300 change the pointer? Is the intended
settle 8 ticks or 300 ns (120 ticks at 400 MHz)?

[132/r191](../logsRefs/132-mrr-banks/readme.md) found raw 70/71=fc00 and
73/74=0000 across all lanes before launch, after done and after freeze.
All 768 sampled bytes were zero. Does fc00 indicate reset or an inaccessible
debug bank? Which positive control can verify access independently of MRR?
