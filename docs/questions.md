<!-- SPDX-License-Identifier: GPL-2.0-or-later -->
# Questions for the specification team (docsClean)

Open questions from the clean team, raised by experiments on the K3 board.
Each question asks for **interface facts** (register indices, values, order,
timing, conditions, data formats) — never for vendor code. Answers should go
into `docsClean/` as usual; the clean team then verifies them on the board
and cites them.

This file keeps **only the questions still open**. Answered questions
(Q1–Q7, F, G, H, J, K, L, M, N, O, P, R, S, T, U, V, W, X, Y, Z, AA1,
AB1–AB4, AC1–AC6, AD1–AD4, AE1, AE2, AF1–AF5, AG1–AG4, AH1, AH2, AI1, AI2, AJ1, AN1–AN26, R1 with the 4800 MT/s envelope) are in
`docsClean/` and in the git history of this file (last full version:
`git show 983586a:docs/questions.md`). docsClean was last read at
`7d6ad38` (2026-12-16).

Notation: PHY CSR indices are host DPHY word indices (ARC address
`0x90000000 + 2*index`); `0x01<d><l><off>` is dbyte `d`, lane `l`, offset
`off` of group `0x01`. "DevInit" is `SequenceCtrl[0]`. Experiments are
`logsRefs/NNN-*/readme.md`.

## AN27 — High-speed MRW control and RDC capture after AN26

[140/r199](../logsRefs/140-rdc-enable/readme.md) holds 1f00a high for
RDC. All 4096 primary RDC bytes match r198 with 1f00a low. Both ranks
give MR8=19 and MR5=ff on D0/D2 at position 32. Only the second Pattern
4 burst yields aa on D1 at position 7. MR33/34 are treated as write-only.

What MR16 and MR20 values and FSP selection should we expect after RxEn?
Which reversible MR12 or MR14 change, timing and restore sequence verify
writes to the active FSP at 6400 MT/s? Should 020041 stay high for RDC
FIFO capture as in MRR, or low as in normal RdDQS?

[141/r200](../logsRefs/141-mrr-config/readme.md) repeated MR16 and
MR20 before and after the RDC series. MR16 reads 45 on repeat, but
the first MR16 after RDC is 00. MR20 reads c4/44 then 44/44 on R0 D0
and zero elsewhere. No 02 appears in the AN26 current window. Please
confirm which MR20 bits are readable on this part and whether an
initial dummy MRR is needed after switching from RDC to MRR.

[142/r201](../logsRefs/142-mrr-interleave/readme.md) moved MR8 to the
first post-RDC read. It yielded 00 on all four lower bytes and later
19. MR16 now reads 45 on all 24 samples. R0 D0 MR20 settles at 43
instead of 44 in 141, with no 02 in the AN26 window. Is a turnaround
delay or dummy command required specifically on the RDC→MRR transition?

[143/r202](../logsRefs/143-mrr-dummy/readme.md) issued two consecutive
MR8 reads after RDC. Primary position 32 gave 00 then 19 on D0 and D2
of both ranks. R1 D0 returned 19 only at 30–32 within 30–36 on the
second read. Does switching to MRR require a command or only a delay?
