<!-- SPDX-License-Identifier: GPL-2.0-or-later -->
# Questions for the specification team (docsClean)

Open questions from the clean team, raised by experiments on the K3 board.
Each question asks for **interface facts** (register indices, values, order,
timing, conditions, data formats) — never for vendor code. Answers should go
into `docsClean/` as usual; the clean team then verifies them on the board
and cites them.

This file keeps **only the questions still open**. Answered questions
(Q1–Q7, F, G, H, J, K, L, M, N, O, P, R, S, T, U, V, W, X, Y, Z, AA1,
AB1–AB4, AC1–AC6, AD1–AD4, AE1, AE2, AF1–AF5, AG1–AG4, AH1, AH2, AI1, AI2, AJ1, AN1–AN19, R1 with the 4800 MT/s envelope) are in
`docsClean/` and in the git history of this file (last full version:
`git show 983586a:docs/questions.md`). docsClean was last read at
`ba23d24` (2026-12-15).

Notation: PHY CSR indices are host DPHY word indices (ARC address
`0x90000000 + 2*index`); `0x01<d><l><off>` is dbyte `d`, lane `l`, offset
`off` of group `0x01`. "DevInit" is `SequenceCtrl[0]`. Experiments are
`logsRefs/NNN-*/readme.md`.

## AN20 — PHY RdDCA, PHY WrDCA and DRAM DFE

For the optional stages in finding #17, what are the K3 6400 MT/s
measurement and commit rules?

- For PHY RdDCA and WrDCA, which three candidate codes and CSR fields
  are swept, in what order and at what granularity? Which ACSM pattern,
  comparator masks, settling times and pass or scoring rule select the
  final duty-cycle values? Which state is saved and restored?
- For DRAM DFE, which MR24 fields and candidate values apply per channel
  and rank? Which burst measures them, how are results aggregated and
  when are the selected MR24 and trained outputs committed?
- For each stage, what determines failure, and which earlier sweeps
  must run again when DisableTrainingLoop is clear?
