<!-- SPDX-License-Identifier: GPL-2.0-or-later -->
# Questions for the specification team (docsClean)

Open questions from the clean team, raised by experiments on the K3 board.
Each question asks for **interface facts** (register indices, values, order,
timing, conditions, data formats) — never for vendor code. Answers should go
into `docsClean/` as usual; the clean team then verifies them on the board
and cites them.

This file keeps **only the questions still open**. Answered questions
(Q1–Q7, F, G, H, J, K, L, M, N, O, P, R, S, T, U, V, W, X, Y, Z, AA1,
AB1–AB4, AC1–AC6, AD1–AD4, AE1, AE2, AF1–AF5, AG1–AG4, AH1, AH2, AI1, AI2, R1 with the 4800 MT/s envelope) are in
`docsClean/` and in the git history of this file (last full version:
`git show 983586a:docs/questions.md`). docsClean was last read at
`2505e39` (2026-12-07).

Notation: PHY CSR indices are host DPHY word indices (ARC address
`0x90000000 + 2*index`); `0x01<d><l><off>` is dbyte `d`, lane `l`, offset
`off` of group `0x01`. "DevInit" is `SequenceCtrl[0]`. Experiments are
`logsRefs/NNN-*/readme.md`.

## Summary

| Id | Topic | Blocks | Status |
|---|---|---|---|
| **AJ1** | WrLvl Part A runs away on 3 of 4 units; Part B `b7 = 0x10` constant | WrLvl (plan A) | new, experiment 040 `r87` |
| **AJ2** | RdDQS one-shot still 243 polls after the broadcast restore | RdDQS (plan A) | new, experiment 040 `r87` |

---

### AJ1 — WrLvl after `2505e39` (experiment 040 `r87`)

With the DQ-feedback routing, the Part B arming and the broadcast restore
of `2505e39`, per unit in the order ChA R0, ChA R1, ChB R0, ChB R1 (the
19-entry table, then `0x02007a = 0` / `0xf0`, `0x02007e = 0`,
`0x01<d>fb5 = 0` on the other channel; MRW `MR18 | 0x48` with `cs = rank`):

- Part A, `0x01<d>0aa` after the 9-burst one-shot / at the end:
  ChA R0 `0x2408` / `0x503f`; **ChA R1 `0x1c38`, `0x1c18` / `0x2000`,
  `0x1c1a`** (tracks); ChB R0 and R1 `0x2408` / `0x503f`.
- Part B: `b7 = 0x0010`, `b8 = 0` on every step, every active dbyte.
- RxEn afterwards trains all four dbytes (6 of 8 in the `E1` range).

1. Only the second unit (ChA R1) tracks. What state must be set before
   Part A that ChA R0 lacks and ChA R1 inherits from the first unit's
   Part B arming (`0x01f0b9/ba = 0xffff`, `0x01ffbe/bf = 0`,
   `0x01<d>fb5 = 1`) or Part B burst (`MR18 = 0xc8` / `0x80` on the
   rank)? Why do ChB R0/R1 run away again?
2. Is the channel selected for the MRW and the bursts only by
   `0x02007a = 0`/`0xf0`, or also by `0x02007e`, `0x020072/73`, or the
   `cs` field? Are the per-rank `MR18 | 0x48` writes sent to one channel
   at a time?
3. Part B: what does `b7 = 0x0010`, `b8 = 0` (constant) mean — 16 failing
   beats and no compared passing beat? Which `b7`/`b8` values does the
   reference read in the `0` and `1` phases?

### AJ2 — RdDQS one-shot still 243 polls (experiment 040 `r87`)

With the broadcast restore of the 15 CSRs (`0x02f057`, `0x01f093`,
`0x01f005`, `0x01f097`, `0x01f08b`, `0x01f095`, `0x02f03d/3e/3f/37/2a/41/74`,
`0x07f011`) and the routing teardown (`0x01f00b/005 = 0`, `0x01f094 = 0`,
`0x01f00a = 1`, `0x01f089/8a/8c/8d = 0`), the 10-slot 1D RDC one-shot at
entry 200 still takes 243 polls (18 without WrLvl). What else does WrLvl
or RxEn leave that lengthens the one-shot (`0x01f0b9/ba = 0xffff` from
the Part B arming? the DRAM `MR18 = 0x80` written at the end of the Part B
burst?), and what restores it?
