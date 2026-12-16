<!-- SPDX-License-Identifier: GPL-2.0-or-later -->
# Questions for the specification team (docsClean)

Open questions from the clean team, raised by experiments on the K3 board.
Each question asks for **interface facts** (register indices, values, order,
timing, conditions, data formats) — never for vendor code. Answers should go
into `docsClean/` as usual; the clean team then verifies them on the board
and cites them.

This file keeps **only the questions still open**. Answered questions
(Q1–Q7, F, G, H, J, K, L, M, N, O, P, R, S, T, U, V, W, X, Y, Z, AA1,
AB1–AB4, AC1–AC6, AD1–AD4, AE1, AE2, AF1–AF5, AG1–AG4, AH1, AH2, AI1, AI2, AJ1, AN1–AN25, R1 with the 4800 MT/s envelope) are in
`docsClean/` and in the git history of this file (last full version:
`git show 983586a:docs/questions.md`). docsClean was last read at
`400b2ff` (2026-12-16).

Notation: PHY CSR indices are host DPHY word indices (ARC address
`0x90000000 + 2*index`); `0x01<d><l><off>` is dbyte `d`, lane `l`, offset
`off` of group `0x01`. "DevInit" is `SequenceCtrl[0]`. Experiments are
`logsRefs/NNN-*/readme.md`.

## AN26 — MRR window and bank selection with the WCK preamble

[135/r194](../logsRefs/135-mrr-wck/readme.md) used the AN25 18-slot
sequence. Both banks end at 28. At position 24, R0 primary reads ff
for MR5 and 00 for MR8 on all dbytes. R1 secondary is invariant even
for RDC. Primary D0/D2 show 19 after position 28 during MR8 and again
at 14–21 during the next MRR. Neither MR33 nor MR34 flips at 24.

Please confirm the four halfwords of slots 9–11 for both ranks,
especially CAS S2 (00d0 vs the RDC template's 0000) and MRR S3
(7f00/7f10). Which bank and absolute positions contain the response
at pointer 28? Does the FIFO require a separate drain or reset between
commands? Please include a measured MR5/MR8 example for each rank.
