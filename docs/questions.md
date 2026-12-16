<!-- SPDX-License-Identifier: GPL-2.0-or-later -->
# Questions for the specification team (docsClean)

Open questions from the clean team, raised by experiments on the K3 board.
Each question asks for **interface facts** (register indices, values, order,
timing, conditions, data formats) — never for vendor code. Answers should go
into `docsClean/` as usual; the clean team then verifies them on the board
and cites them.

This file keeps **only the questions still open**. Answered questions
(Q1–Q7, F, G, H, J, K, L, M, N, O, P, R, S, T, U, V, W, X, Y, Z, AA1,
AB1–AB4, AC1–AC6, AD1–AD4, AE1, AE2, AF1–AF5, AG1–AG4, AH1, AH2, AI1, AI2, AJ1, AN1–AN24, R1 with the 4800 MT/s envelope) are in
`docsClean/` and in the git history of this file (last full version:
`git show 983586a:docs/questions.md`). docsClean was last read at
`ce85224` (2026-12-16).

Notation: PHY CSR indices are host DPHY word indices (ARC address
`0x90000000 + 2*index`); `0x01<d><l><off>` is dbyte `d`, lane `l`, offset
`off` of group `0x01`. "DevInit" is `SequenceCtrl[0]`. Experiments are
`logsRefs/NNN-*/readme.md`.

## AN25 — MRR pointer 12 and identical data across addresses

[133/r192](../logsRefs/133-an24-capture/readme.md) applied AN24. Both
banks show 63 to 12 on every MRR, then 12 to 4 on a single RDC. Freeze
preserves the pointer. MR5, MR8 and both MR33/34 polarities give the
same eight bytes per rank, bank and dbyte. Which pointer and beat range
contain the valid response? Are 73/74 single bits or packed samples?
Please provide a working MR5/MR8 trace with raw 70–74 values, read
latency, capture reset order and expected byte for each bank.

[134/r193](../logsRefs/134-fifo-grid/readme.md) covered all 64 absolute
positions in both banks. Neither MR33 nor MR34 changed with polarity.
Only primary R1 D1 positions 0–1 distinguished MR5 (aa 55) from the
other MRRs (00 00). Are these positions valid after the 63→12 transition?
