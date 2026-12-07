<!-- SPDX-License-Identifier: GPL-2.0-or-later -->
# Questions for the specification team (docsClean)

Open questions from the clean team, raised by experiments on the K3 board.
Each question asks for **interface facts** (register indices, values, order,
timing, conditions, data formats) — never for vendor code. Answers should go
into `docsClean/` as usual; the clean team then verifies them on the board
and cites them.

This file keeps **only the questions still open**. Answered questions
(Q1–Q7, F, G, H, J, K, L, M, N, O, P, R, S, T, U, V, W, X, Y, Z, AA1,
AB1–AB4, AC1–AC6, AD1–AD4, AE1, AE2, R1 with the 4800 MT/s envelope) are in
`docsClean/` and in the git history of this file (last full version:
`git show 983586a:docs/questions.md`). docsClean was last read at
`34dc559` (2026-12-07).

Notation: PHY CSR indices are host DPHY word indices (ARC address
`0x90000000 + 2*index`); `0x01<d><l><off>` is dbyte `d`, lane `l`, offset
`off` of group `0x01`. "DevInit" is `SequenceCtrl[0]`. Experiments are
`logsRefs/NNN-*/readme.md`.

## Summary

| Id | Topic | Blocks | Status |
|---|---|---|---|
| **AF1** | Where DevInit writes `0x01<d>00c/00d = 0x001e` | WrLvl start state (plan A) | new |
| **AF2** | Step 3.6 per-rank latch vs the new `0x01<d>00f` lifecycle | every compare stage (plan A) | new, inconsistency |
| **AF3** | Which writes moved from Step 6.3 to the global post-training epilogue | stage state (plan A) | new |
| AF4 | RdDQS companion CSRs `0x01<d>015/016` | RdDQS commit | new |
| **AF5** | `b7`/`b8` read as counters summing to 180, not `0x0200`/`0x0400` | compare evaluation (plan A) | new, experiment 037 |

---

### AF1 — `0x01<d>00c/00d = 0x001e` in DevInit

`34dc559` says DevInit sets `0x01<d>00c/00d = 0x001e` (WrLvl then moves
them to `~0x009a`), and that they reset to `0`. The DevInit step list in
docsClean/06 and docsClean/07 does not contain this write, and our
DevInit does not write them (experiment 013 found `0x0000` after a
quickboot without Pass 1).

1. In which DevInit step (and under which condition: `Quickboot`,
   `MsgMisc`, `DfiFreqRatio`) are they written, and in which order relative
   to the neighbouring writes?
2. Broadcast (`0x01f00c/00d`) or per dbyte? Is `0x001e` fixed at 6400 and
   4800 MT/s, or derived from a message field?
3. Are other group-`0x01` delay CSRs (`0x01<d>02a/02b`, `0x01<d><l>26..29`,
   `0x01<d>020/021`) given a starting value in DevInit or LPCA, or are they
   `0` until their stage?

### AF2 — Step 3.6 per-rank latch vs the `0x01<d>00f` lifecycle

`34dc559` says `0x01<d>00f` holds **`0x1006`** at the end of DevInit and
through WrLvl, RxEn, RdDQS and WrDq, because each calibration pulse reads
`old_0f = 0x1006`, writes `0x1005` and restores `old_0f & ~1 = 0x1006`.

The per-rank latch in the same chapter (docsClean/07, Step 3.6, "Latch the
per-rank calibration result", items 2 and 4) still reads:

2. `CSR[0x01<r>00f] = (CSR[0x01<r>00f] & ~0x0003) | 0x0001`;
4. `CSR[0x01<r>00f] &= ~0x0001` (a read-modify-write of the **current**
   value).

Read literally, items 2 and 4 give `0x1006 → 0x1005 → 0x1004`, which is
what our DevInit does (`0x1004` at the end, as the earlier answer N1
confirmed). Please correct one of the two descriptions:

1. Is item 4 a restore of the value read **before** item 2 (`old_0f`), or a
   read-modify-write of the live register?
2. The same for the broadcast pulse after the rank loop.

### AF3 — The global post-training epilogue

`34dc559` moves the `Quickboot == 0` restores (`0x020011`, `0x01<r>0a3`,
`0x020072/73`, `0x090808/13`) and `0x02006e = 0` from the end of DevInit
to a "global post-training epilogue" that runs after all enabled stages.

1. Which writes of the former Step 6.3 stay at the end of DevInit
   (`0x02007a/7e`, `0x020042 = 0x0108`, `0x020044`, `0x02f0a0` pulse,
   `0x0000a4 = 1`, the lane state) and which move to the epilogue?
2. So `0x01<r>0a3` stays at the Step 3.3 masked value (`& 0x000c`) through
   all stages? And `0x02006e` keeps which value during the stages (the
   RdDQS preconditions set it to `1`)?
3. With `SequenceCtrl = 0x1001` (DevInit + LPCA only), does the epilogue
   run after LPCA?
4. Is anything else in the epilogue (message-block outputs, `PmuRevision`,
   `CsTestFail`, the `0x07` completion) or does it end with the major
   message?

### AF4 — RdDQS companion CSRs `0x01<d>015/016`

`34dc559` lists `0x01<d>015/016` (`~0x017c..0x0186`) among the CSRs that
RdDQS changes, but the RdDQS contract does not write them. What are they,
and how does RdDQS compute and commit them (1D or 2D pass, per rank)?

### AF5 — `b7` and `b8` read as counters (experiment 037)

With the `d9daa53` preconditions, cold (DevInit + LPCA, RxEn not run),
`0x01<d>f4e` swept 0..126 with the 10-slot 1D RDC burst (`MR33 = 0x3c`,
`MR34 = 0x5a`, `MR31 = MR32 = 0`, `0x020027 = 0xf`): `0x01<d>0bc = 0x01ff`
and `0x01<d>0bd = 0x01ff` on every dbyte at every tap, and lane 0 of dbyte
0 reads **`b7` and `b8` in `0x4d`–`0x66` with `b7 + b8 = 180` at every
tap** (dbyte 1: `b8` = 90 or 97). docsClean says `b7 = 0x0200` (FAIL) /
`0` (PASS) and `b8 = 0x0400` (PASS) / `0x0200` (FAIL).

1. Are `b7`/`b8` fail/pass counters (of what unit: beats, bits, bursts —
   180 per one-shot of 16 bursts?) and the `0x0200`/`0x0400` values of
   `d9daa53` a particular case, or does a CSR select flag vs counter mode?
2. Does "PASS" for the stage loops mean `b7 == 0` exactly (zero errors in
   all 180), as docsClean/07 says?
3. Is a half/half split the expected signature of an untrained receive
   gate (RxEn not run), i.e. random data against the RDC pattern?
