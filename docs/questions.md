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

[136/r195](../logsRefs/136-mrr-order/readme.md) issued 8,8,5,5,8,5.
After the first read, primary D0/D2 on both ranks track the current MA
at 0–4, 30–36 and 46–47 (MR8 = 19, MR5 = ff), the previous MA at
14–20 and zero at 24. D1/D3 read zero. Secondary remains invariant.
How do these positions map to beats and banks? Should only the lower
byte of each channel carry MRR data in this configuration?

[137/r196](../logsRefs/137-mrr-repeat/readme.md) repeated each MR33/34
read. All repeats were zero in primary. R1 D0 also shifted the final
MR5 ff run to 34–41, missing position 32 despite pointer 28.
AN1 calls MR33/34 write-only while AN23 recommends MRR to verify writes.
Which applies to this part? Please specify the valid FIFO window for
direct RDC after each pattern write and whether capture must be reset
between identical RDC bursts.

[138/r197](../logsRefs/138-rdc-reset/readme.md) reset before each RDC
using the MRR procedure. All pointers move 63→28. Primary position 32
tracks MR8/MR5 on D0/D2 of both ranks, but all 4096 primary RDC bytes
are zero across 00, ff, 00 and Pattern 4. Should 1f00a remain set
during RDC? Is CAS S2 = 0000 correct for RDC with capture enabled?

[139/r198](../logsRefs/139-rdc-pulse/readme.md) paired RDC with and
without the reset pulse, keeping 1f00a low during launch. Pointers
move 63→28 and 28→20 respectively. Primary 00 and ff captures remain
zero. Only Pattern 4 without reset yields aa at D1 position 7 on both
ranks. Is a separate data-enable step required after the pointer reset?
