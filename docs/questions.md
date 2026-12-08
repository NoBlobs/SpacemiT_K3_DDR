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
`0058cbe` (2026-12-08).

Notation: PHY CSR indices are host DPHY word indices (ARC address
`0x90000000 + 2*index`); `0x01<d><l><off>` is dbyte `d`, lane `l`, offset
`off` of group `0x01`. "DevInit" is `SequenceCtrl[0]`. Experiments are
`logsRefs/NNN-*/readme.md`.

## Summary

| Id | Topic | Blocks | Status |
|---|---|---|---|
| **AK1** | Which step of the `6c727d2` WrLvl sequence disconnects the Part A feedback | WrLvl (plan A) | reformulated after `0058cbe` |
| **AJ2** | RdDQS one-shot still 243 polls with `0x020042/44 = 0` | RdDQS (plan A) | reformulated after `0058cbe` |

---

### AK1 — What disconnects the WrLvl Part A feedback (experiments 040, 041)

`0058cbe` gives the signature of a working Part A: `0x01<d>0aa` goes
**down** from `0x2000` to `~0x1c18..0x1c3a` on the tracking dbyte, a
different value per dbyte, while a uniform run-up of every dbyte to
`0x503f` means the DRAM WCK2CK feedback does not reach the tracker.

Our board shows both:

- **Tracks** (`040` `r87`, firmware of commit `76a7bf7`, unit ChA R1 only):
  `0x2000` → `0x1c38` / `0x1c18` after the 9-burst one-shot, final
  `0x2000` / `0x1c1a`. That firmware had no `0x020072/73` writes, no
  `0x0200a3` pulse, `0x02007a = 0`, target `MR18 = shadow | 0x48`
  (`0x4d`, no bit 7, no `MR18 | 0x80` before the table), one save before
  the first unit and one restore after the last (no per-unit epilogue,
  no `MR18` restore, no `CAS(WS_OFF)`), and ChA R1 ran right after the
  ChA R0 Part B.
- **Runs away** (`040` `r88`, `041` `r89`/`r90`, the full `6c727d2` per-unit
  sequence): every unit, every dbyte, `0x2408` → `0x503f`. Not changed by
  `0x02003d/3e = 0x0402`, `0x01ffbf = 0`, the other rank's `MR18 = 0x80`,
  target `0x4d`, or `0x02007a = 0` (`041`).

1. Which of the `6c727d2` additions, done in the wrong place or order,
   would disconnect the feedback for every unit: the per-unit epilogue
   (`0x01f00b/005 = 0`, `0x01f094 = 0`, **`0x01f00a = 1`**,
   `0x01f089/8a/8c/8d = 0`, `MR18` restore, `CAS(WS_OFF)`, broadcast
   restore), the channel gating (`0x020072/73`, `0x02007a`, `0x0200a3`
   pulse), or `MR18 | 0x80` before the table? In particular, is
   `0x01f00a` set back to `0` before the next unit's Part A, and by which
   step (the routing enable does not list it)?
2. What does ChA R0 need that ChA R1 inherited in `r87` from the ChA R0
   Part B (DRAM rank 0 after the Part B `MR18 = 0xc8` / `0x80` writes and
   WCK toggles, `0x01<d>02a` of rank 0, `0x01f0b9/ba = 0xffff`,
   `0x01<d>fb5 = 1`, `0x07f060 = 1`)? Is the first unit preceded by a
   WCK2CK warm-up?
3. Which `S3`/`cs` bits of the Part A slots and of the `MR18` MRW address
   the target rank on one channel (`cs_mask = 0x05` / `0x0a` covers both
   channels; our ACSM `cs` field has 2 bits)?

### AJ2 — RdDQS one-shot length after WrLvl / RxEn (experiment 040)

`0058cbe`: `0x020042` and `0x020044` must be `0` before the one-shot,
otherwise the per-slot playback stretches. Our RdDQS arming already writes
both to `0` right before the sweep (and `0x0200a3`, `0x020079` pulses, the
`6c727d2` handoff list), yet the 10-slot 1D RDC one-shot at entry 200 takes
**243 polls** after WrLvl and RxEn (`r87`, `r88`) and 18 without WrLvl
(`037`, `038`).

1. Which other CSR left by WrLvl (or by RxEn after WrLvl) stretches the
   playback: `0x02003d/3e/3f` (pstate-banked; WrLvl writes `0x0402` and
   `(old & 0x3f) | 0x1000` and restores by broadcast `| 0xf000`), the
   `0x020022/23` reset to `0`, `0x0200a3`, `0x02007a/7e`, or a DRAM state?
2. Is the poll count expected to depend on `0x020042/44` only through the
   value latched at a commit pulse (`0x02f0a0`, `0x0200a3`, `0x020079`),
   so that writing `0` without a pulse leaves the stretched timing?
