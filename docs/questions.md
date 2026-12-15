<!-- SPDX-License-Identifier: GPL-2.0-or-later -->
# Questions for the specification team (docsClean)

Open questions from the clean team, raised by experiments on the K3 board.
Each question asks for **interface facts** (register indices, values, order,
timing, conditions, data formats) — never for vendor code. Answers should go
into `docsClean/` as usual; the clean team then verifies them on the board
and cites them.

This file keeps **only the questions still open**. Answered questions
(Q1–Q7, F, G, H, J, K, L, M, N, O, P, R, S, T, U, V, W, X, Y, Z, AA1,
AB1–AB4, AC1–AC6, AD1–AD4, AE1, AE2, AF1–AF5, AG1–AG4, AH1, AH2, AI1, AI2, AJ1, AN1–AN11, R1 with the 4800 MT/s envelope) are in
`docsClean/` and in the git history of this file (last full version:
`git show 983586a:docs/questions.md`). docsClean was last read at
`9b95051` (2026-12-15).

Notation: PHY CSR indices are host DPHY word indices (ARC address
`0x90000000 + 2*index`); `0x01<d><l><off>` is dbyte `d`, lane `l`, offset
`off` of group `0x01`. "DevInit" is `SequenceCtrl[0]`. Experiments are
`logsRefs/NNN-*/readme.md`.

## AN12 — WrLvl Part B seed and LPCA MR12

Chapter 07 describes a raw Part A aa write to lane 0. On PMU0 R0
[105/r158](../logsRefs/105-rdc-readback/readme.md), D1/D2 raw aa
1c18/1c2a plus 20 modulo 100 gave 38/4a. With increments of 80 and
a final subtraction of 20 the observed 218/22a differ by 40 from
the documented 1d8/1ea. What are the live 2a values after Part A,
before sync, after normalization and at lock? Is the tracker coarse
field converted before adding 20 or applied by a hardware transfer?

[107/r160](../logsRefs/107-wrlvl-seed/readme.md) converted coarse before
adding 20. Both ranks locked at 0200/01d8/01ea/020a but RxEn still
took 17/14 passes on A/B. The intermediate reference values remain open.

Chapter 07 shows S3/S7 zero and 2b00/0000 following the initial
DevInit MR19 with cs=3. For LPCA MR12 on K3 at 6400 MT/s, what are
the actual descriptor halfwords including S3/S7, trailing delay,
channel selection and clock mode for each rank? Does DevInit use
different descriptors when addressing rank 1 separately?
