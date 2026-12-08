<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
<!-- Copyright (C) 2026 Thalles Campagnani -->
# 040 — WrLvl with the documented bursts; RxEn trains dbyte 0 (cold, 0x100f)

- **Date:** 2026-12-07
- **Goal:** Plan A: WrLvl with the Part A / Part B bursts of docsClean
  `2137261`, then RxEn mode 0 and the RdDQS compare probe.
- **docsClean claim tested:** `07-training-behavior.md` @ `2137261`, WrLvl
  (15 saved CSRs, table order, Part A 30-slot and Part B 378-slot bursts)
  and the RxEn phase-2 reference trace.
- **Firmware:** this tree; hashes in `inputs.sha256`.
- **U-Boot:** mainline + series + `patches-experimental`, fragment
  `k3_free_wrlvl_probe.config` (`SequenceCtrl = 0x100f`, mailbox log).
- **Configuration:** 6400 MT/s, 2 ranks, cold boot over FDL, FT232 console.

## Firmware changes

From `039`: the Part A and Part B bursts are now those of `2137261`,
generated one slot at a time (`acsm_wrlvl_a_slot()`, `acsm_wrlvl_b_slot()`,
unit-tested; Part B has 378 slots) and written with the gated, verified
SRAM write (`acsm_load_gen()`); the 15 saved CSRs are the documented list.
Reading of the ambiguous parts of the listing: see `src/train/acsm.h` and
question AH1.

## Procedure

`r85`: `tools/bench.sh build/uboot-k3_free_wrlvl_probe/spl/u-boot-spl-mkimage.bin`
over FDL. Probe table: `r85/cmp.txt`.

## Result

PMU0, all stages `status = 0` up to the probe; both ranks give the same
numbers.

- **WrLvl Part A** now moves `0x01<d>0aa`: `0x2000` → **`0x503f`** (coarse
  `0x14`, fine `0x3f`), identical on all four dbytes. Expected fine bits
  `(E1 + 0x20) & 0x3f` = `0x20..0x38`; `0x3f` is the top of the field.
- **WrLvl Part B**: `b7 == 0` at every step on every dbyte, no lock;
  committed `0x053f` (`E1`: `0x0258..0x0280`).
- **RxEn mode 0, dbyte 0: matches the docsClean reference trace.** Phase 1
  `aa = 0x0c1f`; phase 2 `b7`/`b8` alternate on passes 0–11 (`b7 != 0` on the
  odd passes, `b8 != 0` on the even ones), then three `b7 == 0` on passes
  12–14, **15 passes** (history `0xa8`); phase 3 `aa = 0x4c1d` (reference
  `~0x4c11`), **committed `0x045d`**, inside the `E1` range
  `0x044b..0x04fb`.
- RxEn, dbytes 1–3: spurious lock at pass 0 (history `0xf8`, phase 1
  `aa = 0x001f`), committed `0x011f`, as in `039`.
- RdDQS probe: still no passing tap; one-shot now **243 polls** (18
  before); dbyte 0 lane 0 `b7 = 0xb4`, `b8 = 0x3c`; the other dbytes `b8`
  `0x96`/`0x78`/`0x96`.

## Conclusion

1. **First trained value of the free PMU firmware against `E1`:** with
   WrLvl run first, RxEn mode 0 on dbyte 0 follows the documented trace
   pass for pass and commits `0x045d` (`E1` `0x044b..0x04fb`). The RxEn
   implementation and the AG3/AG4 bursts are right.
2. WrLvl is not right yet: Part A converges to the same `0x503f` on all
   dbytes with fine at the field limit, and Part B never sees `b7 != 0`.
   Dbytes 1–3 then fail RxEn the way a missing WrLvl does. Question AI1.
3. The RdDQS probe one-shot takes 243 polls after WrLvl/RxEn instead of 18
   (state left by the stages: `0x020042 = 0x020044 = 0` per the WrLvl
   contract). Question AI2.

## Follow-up `r86`: diagnostics and a swizzle fix

Changes: `rddqs_arm()` no longer writes `0x01<d><l>080 = 0` (it overwrote
the DevInit swizzle identity, against `c2f4224`); new logs: Part A `aa`
after the first one-shot (tag `0x3c0`), raw `b7`/`b8` lane 0 of every
dbyte per Part B step with the poll count (tag `0x3b0`), RxEn phase-2
`b7`/`b8` bits of dbyte 1 (6th word of tag `0x390`). Hashes in
`r86/inputs.sha256`.

- Part A: `0x01<d>0aa = 0x2408` on all dbytes after the 9-burst one-shot,
  `0x503f` after the ten 256-burst one-shots: it moves the same way on
  every dbyte, by about one coarse step per burst group, up to fine `0x3f`
  — it runs away rather than converging on a DQ feedback.
- Part B: **`b7 = b8 = 0` on every step and dbyte** (30 polls per
  one-shot): the comparator does not run at all in Part B, so there is no
  edge to lock on.
- RxEn: unchanged (dbyte 0 trains, `0x045d`). Dbyte 1 reads `b7 == 0`,
  `b8 != 0` on all 15 passes (`0x7fff0000`): it matches from the start,
  hence the lock at pass 0.
- RdDQS probe: still 243 polls; with the swizzle identity, dbyte 0 lane 0
  reads `b7 = b8 = 0x78` (240 beats, half/half); dbytes 1–3 `b8 = 0x01ff`;
  no tap passes. `rddqs_arm()` writes `0x020042 = 0x020044 = 0` in every
  run, so the 243 polls come from other state WrLvl leaves.

## Follow-up `r87`: docsClean `2505e39` (DQ-feedback routing, Part B arming, broadcast restore)

Changes: after the sync burst `0x01f08b = 0`, `0x01f089 = 0x01f08a = 0xff`,
`0x01f005 = 1`, `0x01f094 = 0`, `0x01f00b = 2` (off again at teardown);
per-channel units (ChA dbytes 0–1 with `0x02007a = 0`, ChB dbytes 2–3 with
`0x02007a = 0xf0`, the other channel's `0x01<d>fb5 = 0`), each rank 0 then 1;
`0x020042 = freq_mult | 0x100` before the Part B save; the Part B
comparator arming (`0x01f0b9/ba = 0xffff`, `0x01<d>fb5 = 1`, `0x07f060 = 1`,
`0x01ffbe/bf = 0`, sticky clear, `0x020079` pulse); the 15 CSRs restored by
broadcast (`| 0xf000`). Hashes in `r87/inputs.sha256`. Log tags now carry
`ch << 1 | rank`.

- **RxEn trains all four dbytes** (both ranks lock after the alternating
  passes, history `0xa8` on every dbyte; 19 passes rank 0, 16 rank 1):

  | rank | dbyte 0 | dbyte 1 | dbyte 2 | dbyte 3 |
  |---|---|---|---|---|
  | 0 | `0x045d` | `0x051f` | `0x04a1` | `0x045d` |
  | 1 | `0x03a1` | `0x0461` | `0x04a1` | `0x045d` |

  `E1` range `0x044b..0x04fb`: 6 of 8 inside; rank 0 dbyte 1 is `0x24`
  above, rank 1 dbyte 0 `0xaa` below.
- WrLvl Part A: ChA rank 1 now tracks (`0x2000` → `0x1c38`/`0x1c18` after the
  first one-shot, final `0x2000`/`0x1c1a`), but ChA rank 0 and ChB ranks 0
  and 1 still run away to `0x503f` (`0x2408` after the first one-shot).
- WrLvl Part B: the comparator now runs: `b7 = 0x0010`, `b8 = 0` on every
  step of every active dbyte (constant), so it never sees the
  `b7 != 0 → 0` edge; committed `0x053f` / `0x0580` / `0x059a`.
- RdDQS probe: still **243 polls** per one-shot after the broadcast
  restore; dbyte 0 lane 0 `b7 = b8 = 0x78`, no tap passes.

## Follow-up `r88`: docsClean `6c727d2` (channel gating, `MR18 | 0x80`, handoff)

Changes: per unit, channel gating with `0x02007a` as a disable mask (ChA
`0x00f0`, ChB `0x000f`) and `0x020072/73` per channel, `0x0200a3` pulse;
save and broadcast restore per unit; `MR18 | 0x80` + 20 µs before the table;
Part A `MR18 = shadow | 0xc8` (`0xcd`), then `shadow | 0x80`; Part B setup
with the bracketed `0x020042/44` write and the pre-Part-B sync burst;
commit with the bracketed `0x020042/44 = 0`; epilogue: routing off,
`0x020022/23 = 0`, `MR18` back to the shadow + 20 µs + `CAS(WS_OFF)`,
both-channel gating. RdDQS arming: `0x07f060 = 0x008c`, `0x07f065 = 0`,
`0x01f0b9 = 0x00ff`, `0x0200a3` and `0x020079` pulses. RxEn epilogue:
`0x020041 = 0`, `0x02f0a0` pulse. The image hash is in `r88/FSBL.sha256`.

- RxEn: both ranks now give the same values, `0x045d`, `0x051f`, `0x04a1`,
  `0x045d` (dbytes 0–3).
- WrLvl Part A: **runs away on all four units** (`0x2408` after the first
  one-shot, `0x503f` at the end), including ChA R1, which tracked in `r87`.
- Part B: `b7 = 0x0010`, `b8 = 0` on every step (the documented mismatch
  phase), no lock.
- RdDQS probe: still 243 polls; dbyte 0 `0bc = 0` now (`b8 = 0x78`).

In `r87` the unit that tracked (ChA R1) was the only one that ran after a
Part B without a restore in between: it inherited `0x02003d/3e = 0x0402`
and `0x01ffbf = 0`. Next run (`041`): one variant per unit to isolate it.

## Documentation updated

- `docs/questions.md` — AI1, AI2
- `logsRefs/README.md` — entry `040`
