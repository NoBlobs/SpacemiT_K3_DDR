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
`266c656` (2026-12-15).

Notation: PHY CSR indices are host DPHY word indices (ARC address
`0x90000000 + 2*index`); `0x01<d><l><off>` is dbyte `d`, lane `l`, offset
`off` of group `0x01`. "DevInit" is `SequenceCtrl[0]`. Experiments are
`logsRefs/NNN-*/readme.md`.

## AN6 — RxEn mode 0 MRW rank selection

AN5 gives the temporary and pattern MRW timings. For both sequences
on the dual-rank board, does the passing reference use CS 3 once
before the rank loop or CS 1 and 2 separately inside it? Which
S3/S7 companion bits are set on the MRW slots?

[086/r138](../logsRefs/086-rxen-an5/readme.md) used AN5 timing and
CS 3 once before the rank loop. Both ranks entered phase 2 at
1002/0400/0c3e/1002, took 18 passes and committed 0421/04e1/045f/0421.
All 768 main-lane RDC counter pairs matched 082.
