<!-- SPDX-License-Identifier: GPL-2.0-or-later -->
# Questions for the specification team (docsClean)

Open questions from the clean team, raised by experiments on the K3 board.
Each question asks for **interface facts** (register indices, values, order,
timing, conditions, data formats) — never for vendor code. Answers should go
into `docsClean/` as usual; the clean team then verifies them on the board
and cites them.

This file keeps **only the questions still open**. Answered questions
(Q1–Q7, F, G, H, J, K, L, M, N, O, P, R, S, T, U, V, W, X, Y, Z, AA1,
AB1–AB4, AC1, AC2, AC5, AD1–AD4, R1 with the 4800 MT/s envelope) are in
`docsClean/` and in the git history of this file (last full version:
`git show 983586a:docs/questions.md`). docsClean was last read at
`fec7e62` (2026-12-07).

Notation: PHY CSR indices are host DPHY word indices (ARC address
`0x90000000 + 2*index`); `0x01<d><l><off>` is dbyte `d`, lane `l`, offset
`off` of group `0x01`. "DevInit" is `SequenceCtrl[0]`, "LPCA" is
`SequenceCtrl[12]`. Experiments are `logsRefs/NNN-*/readme.md`.

## Summary (priority order)

| Id | Topic | Blocks | Status |
|---|---|---|---|
| **AE1** | `0x01<d>00f` during the training stages: `0x1004` or `0x1006` | every compare stage (plan A) | new, inconsistency |
| **AE2** | `0x020011` during the training stages: `0x006f` or `0x000f` | every compare stage (plan A) | new, inconsistency |
| AC4 | Nominal write-path values without WrLvl; write forwarding | plan B | open (2 parts) |
| AC3 | Which CSRs a full training changes | plan B | open (reduced) |
| AC6 | The message-block write window with `0xc0080 = 3` | confirmation | open (reduced) |

---

## 1. Inconsistencies in the training preconditions (plan A)

`d9daa53` and `fec7e62` give the live register state before the first
RdDQS burst. Two of those values differ from what docsClean says DevInit
leaves, and our firmware follows the DevInit description. Since a wrong
value here may again keep the compare from working, please state which one
holds at the start of WrLvl, RxEn, RdDQS and WrDq, and who writes it.

### AE1 — `0x01<d>00f`: `0x1004` or `0x1006`?

- docsClean/07 (DevInit Step 3.5/3.6 lifecycle): the host table writes
  `0x1086`, Step 3.5 makes it `0x1006`, **Step 3.6 leaves `0x1004`**, the
  host post-training table writes `0x1089`. Our DevInit ends with `0x1004`
  (confirmed in the earlier answer N1).
- docsClean/07 (RdDQS preconditions, `d9daa53`): `CSR[0x01000f] = 0x1006`
  "during training, before host post-training sets `0x1089`".

1. Which value does `0x01<d>00f` hold when the training stages run?
2. If `0x1006`: which stage or step writes it back after Step 3.6, and is
   it written for every dbyte (`0x01<d>00f`, `d = 0..3`) or only dbyte 0?

### AE2 — `0x020011`: `0x006f` or `0x000f`?

- docsClean/06 and the answers K2/M1: in a full training with
  `Quickboot == 0`, Step 6.3 restores `0x020011` from `0x8000042a`, and all
  15 FDL reference captures end with `0x020011 = 0x006f`.
- docsClean/07 (RdDQS preconditions, `d9daa53`): `CSR[0x020011] = 0x000f`.

1. Which value does `0x020011` hold when the training stages run, and
   which value at the end of the run?
2. If it changes between DevInit and the stages: where (stage, step) and
   with which write?
3. Bit 5 of the saved pre-training `0x020011` enables the 2D WrDq passes
   (docsClean/07, WrDq). Is that the value saved before Step 3.5 (`0x006f`)
   or a value seen at the start of WrDq?

---

## 2. Software training from the host (plan B)

Plan B trains from the host CPU: the PMU runs DevInit + LPCA only
(`SequenceCtrl = 0x1001`), the host applies the post-training table,
enables the DDRC and judges each delay by CPU reads through the DDRC
(experiments 025, 035, r80). `fec7e62` answered most of it (host CSR
access, commit triad, read stall); these parts are left.

### AC4 — Write path without WrLvl (reduced)

`fec7e62` says host writes need calibrated `0x01<d>00c/00d` (`~0x97..0x9c`),
`0x01<d>02a/2b` (`~0x200..0x280`) and `0x01<d><l>26..29` (`~0xb9..0xba`),
none of which the host pre-training table writes.

1. docsClean/07 also says `SequenceCtrl = 0x0009` (DevInit + RdDQS)
   "skips WrLvl and RxEn because the pre-training tables already hold
   nominal leveling values". Which table and which values are meant, given
   that these registers reset to `0` and the host tables do not write them?
2. Does the DDRC forward write data to a read of the same address in the
   same burst window, so that a read right after a write can return data
   that never reached the DRAM? (Experiment 035: written words never read
   back, first reads repeat every 64 bytes.)

### AC3 — Which CSRs a full training changes (reduced)

The per-stage contracts now name the committed CSRs. To check a host-side
or PMU training against the reference in one step: which `phypara`
entries differ between the state after DevInit + LPCA and the end of a
full `0x125f` run (index list, or the stage that writes each)?

### AC6 — Message-block write window (reduced)

`fec7e62` says host DMEM access (`0x58000`–`0x5ffff`) needs
`0xc0080 = 7`. On the board, after the pre-training table (which leaves
`0xc0080 = 3`), a single store to `0x58008` was ignored, but rewriting the
whole block (`0xa0` halfwords) in increasing order from `0x58000` after
`0xd0000 = 0` was accepted (experiment 035), and the quickboot path has
always written the message block the same way. Is the rule "`0xc0080 = 7`",
an address-order rule, or both? Does it also apply to the DMEM data area
at `0x5a000`?
