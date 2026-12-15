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
`4a10326` (2026-12-14).

Notation: PHY CSR indices are host DPHY word indices (ARC address
`0x90000000 + 2*index`); `0x01<d><l><off>` is dbyte `d`, lane `l`, offset
`off` of group `0x01`. "DevInit" is `SequenceCtrl[0]`. Experiments are
`logsRefs/NNN-*/readme.md`.

## AN3 — RDC reception after [AN2](../docsClean/appendix-wrlvl-rdc.md#an2)

[070/r122](../logsRefs/070-rdc-an2/readme.md) used the five-MRW
sequence per rank and scanned all 128 inner offsets at four Vrefs
per edge. Best b7 on lanes 0–7 was 510 rising and 469 falling on
both ranks, with complete counts. What are the exact rank-specific
words for slots 200–217 and the channel gate readbacks at the first
passing RDC launch? Does PG setup need to be replayed after each
rank's MRWs if it was already programmed before the first MRW?

[071/r123](../logsRefs/071-rdc-constant/readme.md) wrote zero to
07f024..2b followed by 07f060 = 0085. Before each of 24 shots,
64 of 72 per-lane words still read nonzero. Which lanes does this
broadcast address cover, and does it require a separate enable?

[072/r124](../logsRefs/072-rdc-direct/readme.md) confirmed all 72 PG
words zero with direct writes. Neither rank followed MR33/34 requests
00 → ff → 00 with MR31/32 zero. Dbytes 0,2,3 stayed near 1536/2048
errors and dbyte 1 stayed at zero after the first shot. Which status
or trace can distinguish an ineffective MRW from missing RDC data?

[073/r125](../logsRefs/073-rdc-pg-flip/readme.md) read 20072/73/7e/7a
as 3/3/0/0 on all 24 shots. PG inversion nearly exchanged b7 and b8
within each MRW block. Are any additional channel or rank selectors
required specifically for the constant-pattern reception check?

[074/r126](../logsRefs/074-rdc-reverse/readme.md) reversed the MR33/34
blocks to ff, 00, ff. All 768 main-lane counter pairs matched 073
exactly. Both runs issued the normal 36/a5 setup before those blocks.
When can a subsequent MRW replace that initial pattern for RDC?

[075/r127](../logsRefs/075-rdc-preamble/readme.md) also changed the
RDC preamble to MR33/34 = ff/ff and MR31/32 = 00/00. All 768 pairs
still matched 074. Does the bb pulse immediately clear visible b7/b8
or do they retain the previous result until the next launch?
