<!-- SPDX-License-Identifier: GPL-2.0-or-later -->
# Questions for the specification team (docsClean)

Open questions from the clean team, raised by experiments on the K3 board.
Each question asks for **interface facts** (register indices, values, order,
timing, conditions, data formats) — never for vendor code. Answers should go
into `docsClean/` as usual; the clean team then verifies them on the board
and cites them.

This file keeps **only the questions still open**. Answered questions
(Q1–Q7, F, G, H, J, K, L, M, N, O, P, R, S, T, U, V, W, X, Y, Z, AA1,
AB1–AB4, AC1–AC6, AD1–AD4, AE1, AE2, AF1–AF5, AG1–AG4, AH1, AH2, AI1, AI2, AJ1, AN1–AN16, R1 with the 4800 MT/s envelope) are in
`docsClean/` and in the git history of this file (last full version:
`git show 983586a:docs/questions.md`). docsClean was last read at
`835d408` (2026-12-15).

Notation: PHY CSR indices are host DPHY word indices (ARC address
`0x90000000 + 2*index`); `0x01<d><l><off>` is dbyte `d`, lane `l`, offset
`off` of group `0x01`. "DevInit" is `SequenceCtrl[0]`. Experiments are
`logsRefs/NNN-*/readme.md`.

## AN17 — Cold FSP switch delay and first RDC

[125/r183](../logsRefs/125-cold-an16/readme.md) matched AN16 slot counts.
What delay and clock state apply between the two final 12-slot launches?
Is there a required operation between the last RxEn restore and the
first five-MRW RDC setup to make the selected FSP active for reads?

## AN18 — RdDQS axes and Pattern 0 slots

For K3, can chapter 07 be reconciled with the appendix on the meaning of
`4e/4f` and `10..13`? We use the former for the outer VrefDAC and the
latter for the packed delay. Does this hold for both 1D and 2D?

For 6400 MT/s, what are the four halfwords of each slot in the Pattern 0
WFF/RFF sequence for RdDQS 2D and WrDq, including rank-dependent flags?
The current table covers 200–219. Chapter 07 also reports 200–221.
Which configuration selects each length?

## AN19 — MxRdLat measurement

What are the 11 slots, rank/channel selection, initial comparator controls,
candidate order, pass condition on `0x01<d>0bd` and aggregation rule across
ranks for the measurement before adding `DFIMRLMargin`? Chapter 07 gives
the final CSR destinations and saturation rule.
