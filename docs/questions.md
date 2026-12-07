<!-- SPDX-License-Identifier: GPL-2.0-or-later -->
# Questions for the specification team (docsClean)

Open questions from the clean team, raised by experiments on the K3 board.
Each question asks for **interface facts** (register indices, values, order,
timing, conditions, data formats) — never for vendor code. Answers should go
into `docsClean/` as usual; the clean team then verifies them on the board
and cites them.

This file keeps **only the questions still open**. Answered questions
(Q1–Q7, F, G, H, J, K, L, M, N, O, P, R, S, T, U, V, W, X, Y, Z, AA1,
AB1–AB4, AC1–AC6, AD1–AD4, AE1, AE2, AF1–AF5, AG1–AG4, R1 with the 4800 MT/s envelope) are in
`docsClean/` and in the git history of this file (last full version:
`git show 983586a:docs/questions.md`). docsClean was last read at
`e56f1e7` (2026-12-07).

Notation: PHY CSR indices are host DPHY word indices (ARC address
`0x90000000 + 2*index`); `0x01<d><l><off>` is dbyte `d`, lane `l`, offset
`off` of group `0x01`. "DevInit" is `SequenceCtrl[0]`. Experiments are
`logsRefs/NNN-*/readme.md`.

## Summary

| Id | Topic | Blocks | Status |
|---|---|---|---|
| **AH1** | WrLvl complete register sequence (bursts, MR18, commit) | WrLvl, and RxEn after it (plan A) | new, experiment 038 |
| **AH2** | Does RxEn mode 0 need WrLvl first? | RxEn (plan A) | new, experiment 038 |

---

### AH1 — WrLvl: complete register sequence

docsClean/07 "WrLvl (`SequenceCtrl[1]`, per rank)" gives the pre-table setup,
the 19-entry table and the sweep, but not, as RxEn mode 0 now does:

1. the SRAM halfwords (`S0..S3`) of the 3-command `DES/NOP` sync burst
   ("`flags = 0x41 << 19`, `cycles = 4`, `cs = rank_mask`" …) and of the
   burst fired at each sweep step (slots, start/end `0x020022/23`,
   `0x020027`), for rank 0 and rank 1 at `DfiFreqRatio = 4`;
2. the DRAM side: which MRs enable and disable WCK2CK leveling (`MR18`
   `OP[6]`?) and when, per rank or broadcast;
3. the sweep: the start value written to `0x01<d>f2a/2b`, the
   "normalizes modulo `DfiFreqRatio << 6`" step, the exact iteration (fine
   and coarse fields, 11 iterations, `coarse += 2`), what `b7` (lane 0)
   reads before and after the edge (as given for RxEn phase 2: `b7 + b8`
   per step and the expected sequence), and where the result is committed
   (`0x01<d>02a + r`? `0x01<d>00c/00d`? the `- 0x20`);
4. the per-rank order with RxEn, and which state WrLvl leaves for RxEn
   (`0x020042`, `0x020044`, `0x02003d/3e`, `0x02003f`, `MR18`).

### AH2 — Is WrLvl a precondition of RxEn mode 0?

With `SequenceCtrl = 0x100d` (DevInit + LPCA + RxEn + RdDQS, no WrLvl), cold,
the documented phase-1/2 bursts (experiment 038 `r83`): dbytes 0, 2, 3 read
`b7 != 0`, `b8 = 0` on all 40 phase-2 passes (no beat matches) and dbyte 1
reads `b7 = 0` from the first pass; phase 1 leaves `aa = 0x0c21` (dbyte 1:
`0x001f`). Does RxEn mode 0 find the preamble only after WrLvl (WCK2CK
aligned), or should it work in a `0x100d` run? Which of the listed
reference values (`b7`/`b8` alternating, three zeros at pass 12) were taken
with WrLvl enabled?
