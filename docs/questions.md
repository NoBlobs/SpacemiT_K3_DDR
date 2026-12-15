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
`fece174` (2026-12-15).

Notation: PHY CSR indices are host DPHY word indices (ARC address
`0x90000000 + 2*index`); `0x01<d><l><off>` is dbyte `d`, lane `l`, offset
`off` of group `0x01`. "DevInit" is `SequenceCtrl[0]`. Experiments are
`logsRefs/NNN-*/readme.md`.

## AN7 — Phase 1 routing after AN6

[087/r139](../logsRefs/087-rxen-an6/readme.md) confirmed all four
channel selections. Keeping each channel selected through phases 1–3
gave 1002/0400 on ChA and 0c3e/1002 on ChB at phase 2 entry on both
ranks. Does the reference maintain single-channel gating through all
three phases? What are 2002a, 20037, 20041 and per-dbyte a7/b1/b9/ba
immediately before the first 97 bursts? Is any routing or tracker
configuration reapplied after the two MRW blocks?

[088/r140](../logsRefs/088-rxen-routing/readme.md) measured
2002a/37/41 = 1/041c/1 and a7/b1/b9/ba = 0200/0182/1/1 on every
unit immediately before phase 1. Does the temporary SRAM write gate
used in experiment 020 affect slot 0 tracking even after restoration?

[089/r141](../logsRefs/089-rxen-arm/readme.md) moved b9/ba before
phase 1 SRAM loading. Both ranks still took 18 passes on A and 15
on B. The 768 main-lane RDC pairs matched 088.
