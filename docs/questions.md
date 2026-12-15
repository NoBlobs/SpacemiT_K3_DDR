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
`d24f7f6` (2026-12-15).

Notation: PHY CSR indices are host DPHY word indices (ARC address
`0x90000000 + 2*index`); `0x01<d><l><off>` is dbyte `d`, lane `l`, offset
`off` of group `0x01`. "DevInit" is `SequenceCtrl[0]`. Experiments are
`logsRefs/NNN-*/readme.md`.

## AN8 — PMU-side ACSM SRAM access during RxEn

AN7 addresses the host gate 0d0000 and states that 2002a stays 1.
Our ARC firmware temporarily sets 20041/2002a to 0 and 20037[6] to 1
for verified SRAM writes, then restores the routing before launch.
[020](../logsRefs/020-acsm-sram-write-gate/readme.md) tested entry 200.
[088](../logsRefs/088-rxen-routing/readme.md) confirmed the expected
pre-launch values but did not establish equivalence during loading.

For slot 0, what ARC address and PMU-side access sequence does the
reference use to load the temporary MRWs, pattern MRWs and phases 1
and 2 while keeping 2002a high? Is direct readback valid in that state?
Does temporarily toggling 20041/2002a and 20037[6] affect tracking
even after restoration?

[090/r142](../logsRefs/090-rxen-direct/readme.md) verified all 136
halfwords after direct phase 1 writes on each of A0/B0/A1/B1 without
fallback. MRW and phase 2 still switched the gate. RDC matched 089.

[091/r143](../logsRefs/091-rxen-direct-all/readme.md) verified all
1632 halfwords across the 16 direct loads without fallback. Both MRW
blocks and phases 1 and 2 now use direct writes. All 768 main-lane
RDC pairs still matched 090. Are there timing limits between loading
the blocks and launching the bursts?

[092/r144](../logsRefs/092-rxen-quiet/readme.md) deferred gate logging
and suppressed successful load messages. Both ranks still took 18
passes on A and 15 on B. All 768 main-lane RDC pairs matched 091.

[093/r145](../logsRefs/093-rxen-seed/readme.md) shifted the initial
aa by +32 fine steps. Both ranks committed 03ff/04ff/047d/03ff but
all 768 main-lane RDC pairs matched 092. Are b7/b8 meaningful while
b1 = 0182, and what values are expected after the first 97 bursts?

[094/r146](../logsRefs/094-rxen-counts/readme.md) measured D1 lane 0
b7/b8 = 0/776 on both ranks after 97 bursts and 8/776 after the
single burst. Does the phase detector use the PG comparison result
or sample RDQS independently of the expected words?
