<!-- SPDX-License-Identifier: GPL-2.0-or-later -->
# Questions for the specification team (docsClean)

Open questions from the clean team, raised by experiments on the K3 board.
Each question asks for **interface facts** (register indices, values, order,
timing, conditions, data formats) — never for vendor code. Answers should go
into `docsClean/` as usual; the clean team then verifies them on the board
and cites them.

This file keeps **only the questions still open**. Answered questions
(Q1–Q7, F, G, H, J, K, L, M, N, O, P, R, S, T, U, V, W, X, Y, Z, AA1,
AB1–AB4, AC1–AC6, AD1–AD4, AE1, AE2, AF1–AF5, AG1–AG4, AH1, AH2, AI1, AI2, AJ1, AN1–AN27, R1 with the 4800 MT/s envelope) are in
`docsClean/` and in the git history of this file (last full version:
`git show 983586a:docs/questions.md`). docsClean was last read at
`e163c3e` (2026-12-17).

Notation: PHY CSR indices are host DPHY word indices (ARC address
`0x90000000 + 2*index`); `0x01<d><l><off>` is dbyte `d`, lane `l`, offset
`off` of group `0x01`. "DevInit" is `SequenceCtrl[0]`. Experiments are
`logsRefs/NNN-*/readme.md`.

## AN28 — Isolated MR14 works but RDC remains invariant

[144/r203](../logsRefs/144-mr14-toggle/readme.md) verified MR16 = 45
and MR14 = 28→29→28 on D0/D2 of both ranks at 6400 MT/s. Captures
after the five-MRW batch still give zero for both 00 and ff. Pattern 4
only yields aa on D1 at position 7 of the second burst on each rank.

Can MR20, MR33, MR34, MR31 and MR32 be issued as separate four-slot
launches with the same timing and wait as MR14? What command spacing
or synchronization is required between the last MRW and CAS(WS_RD)?
Please provide expected primary FIFO bytes and positions for a working
single-rank ff RDC capture with 020041 = 1 and 01f00a = 1.

[145/r204](../logsRefs/145-rdc-isolated/readme.md) split all five MRWs
into four-slot launches with 1 µs waits. MR14 still toggles correctly.
All 4096 primary RDC bytes match r203. When alternating FIFO and b7/b8
observations on one rank and pattern, which resets or re-arming steps
are required beyond switching 020041 and 020007 as specified in AN27?

[146/r205](../logsRefs/146-rdc-paired/readme.md) paired FIFO and
comparator launches without intervening MRWs. Only D1 lanes 1,3,5,7
on both ranks responded to Pattern 4 (386/638 for PG zero, 528/496
for PG ones). The FIFO shows aa at D1 position 7. Are b7/b8 lane indices
before or after the 080–087 mapping? Which MR31/32 bits select each
byte when testing inversion independently of MR33/34?
