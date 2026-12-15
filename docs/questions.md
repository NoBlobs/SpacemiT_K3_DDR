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
`417841d` (2026-12-14).

Notation: PHY CSR indices are host DPHY word indices (ARC address
`0x90000000 + 2*index`); `0x01<d><l><off>` is dbyte `d`, lane `l`, offset
`off` of group `0x01`. "DevInit" is `SequenceCtrl[0]`. Experiments are
`logsRefs/NNN-*/readme.md`.

## AN1 — 1D RDC edge alignment

[059/r111](../logsRefs/059-rdc-packed/readme.md) used 417841d packing
and Pattern 4. Both ranks received 01ff and failed 01ff throughout the
grid, b7 range 469–599. Outer 4e and 4f moved together, 32–92 step 4.
What are the paired 4e/4f values and active edge masks at a passing
reference point? During the first edge sweep, is the other edge held
at its seed, offset, or excluded from comparison?

[060/r112](../logsRefs/060-rdc-edges/readme.md) swept each edge
separately with the other held at its seed. No lane passed. All 36 R1
lanes showed identical b7/b8 extrema across the two sweeps. Which PG
words feed the expected comparator data during 1D RDC, and when are
they latched relative to the launch?

[061/r113](../logsRefs/061-rdc-invert/readme.md) inverted lane 0 PG
words 070024..2b without an extra pulse. On both ranks b7 changed
554–555 to 469–470 and back on dbytes 0, 2 and 3. Dbyte 1 stayed
near 512/512. Does the first captured UI correspond to bit 0 of MR33,
and how is the 16-bit sequence ordered relative to the two edges?

[062/r114](../logsRefs/062-rdc-constants/readme.md) changed only lane 0
PG words. On dbyte 1 both ranks gave b7/b8 = 0/1024 with expected zeros
and 1024/0 with expected ones. The corresponding bc values were 01ff
and 01fe. Does bc indicate any matching beat, reception, or another
condition? How should lane validity be checked for constant patterns?

[063/r115](../logsRefs/063-rdc-mr-invert/readme.md) requested MR33/34
36/a5, c9/5a, then 36/a5 with CS mask 3. Dbyte 1 b7 dropped from 512
to 256 on R0 and stayed there through restoration and R1. The
[064/r116](../logsRefs/064-rdc-mr-control/readme.md) control repeated
36/a5 on the same schedule without the drop. In
[065/r117](../logsRefs/065-rdc-mr-early/readme.md) the drop moved with
c9/5a to shot 8 and persisted after two restore requests. What rank
selection, timing and state transitions does AN1 require between MRW
and RDC? How can the active MR33/34 values be verified per rank?
