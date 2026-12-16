<!-- SPDX-License-Identifier: GPL-2.0-or-later -->
# Questions for the specification team (docsClean)

Open questions from the clean team, raised by experiments on the K3 board.
Each question asks for **interface facts** (register indices, values, order,
timing, conditions, data formats) — never for vendor code. Answers should go
into `docsClean/` as usual; the clean team then verifies them on the board
and cites them.

This file keeps **only the questions still open**. Answered questions
(Q1–Q7, F, G, H, J, K, L, M, N, O, P, R, S, T, U, V, W, X, Y, Z, AA1,
AB1–AB4, AC1–AC6, AD1–AD4, AE1, AE2, AF1–AF5, AG1–AG4, AH1, AH2, AI1, AI2, AJ1, AN1–AN13, R1 with the 4800 MT/s envelope) are in
`docsClean/` and in the git history of this file (last full version:
`git show 983586a:docs/questions.md`). docsClean was last read at
`4b7ad7e` (2026-12-15).

Notation: PHY CSR indices are host DPHY word indices (ARC address
`0x90000000 + 2*index`); `0x01<d><l><off>` is dbyte `d`, lane `l`, offset
`off` of group `0x01`. "DevInit" is `SequenceCtrl[0]`. Experiments are
`logsRefs/NNN-*/readme.md`.

## AN14 — Exact AN13 payloads at 6400 MT/s

For cold PMU0 MsgMisc=01, does the post-reset flush consist of
one 4b00/0000 pair? Is the initial MR28 operand the unmodified A0
shadow? Does Batch 3 use the chapter 07 active table order (MR16 first,
then 19/18/1/2/3/10/11/17/12/14/15/20/22/24/30/37/40/41)?
Please confirm the slot count and whether the per-unit ZQ MPC also
uses OP 86 with a single 16-unit trailing NOP.

## AN15 — RdDQS capture enable at 6400 MT/s

Chapter 07 line 534 reports 0100b9 = 0001 immediately before RdDQS.
Line 615 specifies 01f0b9 = 00ff for launch. For Pattern 4 slots
200–217, what value is written by broadcast and what does each dbyte
read back just before the first launch? Are the upper bits implemented?
Does Pattern 0 in 2D require a different setting?

[123/r179](../logsRefs/123-rdc-b9/readme.md) confirmed b9/ba = 1/1
on all four dbytes after writing 1, with 70060/65 = 0085/01ff.
All 768 main-lane pairs matched r177, which wrote 00ff to b9.
