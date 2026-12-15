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
`a05fd39` (2026-12-14).

Notation: PHY CSR indices are host DPHY word indices (ARC address
`0x90000000 + 2*index`); `0x01<d><l><off>` is dbyte `d`, lane `l`, offset
`off` of group `0x01`. "DevInit" is `SequenceCtrl[0]`. Experiments are
`logsRefs/NNN-*/readme.md`.

## AN2 — Clarifications after [AN1](../docsClean/appendix-wrlvl-rdc.md#an1)

1. How do logical channel/rank masks 05 and 0a map to the two-bit
   ACSM CS field and channel CSRs? Please provide the MR33 = 36
   descriptor words and channel enables for R0 and R1 on both channels.
   The current encoder masks cs with 3, so 05/0a encode exactly as
   01/02. Does 03 in the descriptor mean the same as logical mask 03?
2. In [062/r114](../logsRefs/062-rdc-constants/readme.md), 15 lane
   observations contradict bc[l] iff b8 > 0. R0 shot 9 dbyte 0 lane 0
   has bc = 01fe and b7/b8 = 771/253 decimal. Are these summaries
   sampled over a different interval, or subject to a threshold or
   clear/read ordering? [067/r119](../logsRefs/067-rdc-repeat/readme.md)
   also shows bc = 01aa with lane 0 b7/b8 = 277/235 on R0 shot 20
   dbyte 0 at repeat 07. What should bd report in that case?
3. AL1 reserves packed bit 7 at 6400 MT/s. Does AN1 ever swap the
   masks on this configuration, and if so which input controls it?
4. For the constant-pattern check, which side stays fixed? Changing
   both DRAM and expected words together should preserve a match on
   a working line. Which counters are expected for each combination?
5. For the five-MRW setup, what are the exact NOP descriptor values,
   slot indices and stop slot at ratio 4 for the stated 34 DFI clocks?
   Is MR46 omitted unconditionally or only when already clear?
6. [069/r121](../logsRefs/069-rdc-edge-vref/readme.md) measured
   b7 = 469–777 of 1024 across four Vrefs per edge and 16 delays.
   Which CSR sequence makes new 4e/4f and packed delays effective
   between RDC shots? Is the 02f0a0 pulse needed again after each tap?
