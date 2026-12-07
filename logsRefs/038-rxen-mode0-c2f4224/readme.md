<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
<!-- Copyright (C) 2026 Thalles Campagnani -->
# 038 — RxEn mode 0 from the docsClean contract (cold, DevInit + LPCA + RxEn + RdDQS)

- **Date:** 2026-12-07
- **Goal:** Plan A: train the receive gate with RxEn mode 0 and check that the
  RdDQS compare of `037` then finds a read window (`b7 == 0`).
- **docsClean claim tested:** `07-training-behavior.md` @ `c2f4224`, RxEn
  "When `MR20_A0[1:0] != 0` (K3 reference path, mode `0` — complete register
  sequence)" (from `fec7e62`); Step 6.3 / global epilogue and the DQ
  swizzle identity (`c2f4224`).
- **Firmware:** this tree; `imem`/`dmem` SHA-256 in `inputs.sha256` (same
  bytes as `build/train/train.*.bin`).
- **U-Boot:** mainline + series + `patches-experimental`, fragment
  `k3_free_rxen_probe.config` (`SequenceCtrl = 0x100d`, mailbox log).
- **Configuration:** 6400 MT/s, 2 ranks, cold boot over FDL, serial on the
  FT232 adapter.

## Firmware changes

- DevInit (`c2f4224`): no `0x01<d>00c/00d = 0x001e` and no `0x000a4 = 1`
  (both belong to the WCK2DQI/WCK2DQO oscillators in WrDq); the DQ bit
  swizzle `0x01<d>080..087` is saved and set to identity `0..7`; the
  epilogue clears `0x01f0b3/b4` and restores the swizzle.
- RxEn: `MR20_A0[1:0] != 0` now selects mode 0 (`rxen_mode0()`), steps 1–6 of
  the contract: routing and PG clear, `MR10 = 0x59`, `MR46 = 0`,
  `MR18 | 0x10`, `MR31..34 = 0`; per rank the 16-entry table, phase 1
  (`b9 = ba = 1`, one-shot `0x0060`, `aa + 0x20`, one-shot `0`), phase 2
  (`b3 = b4 = 0x1ff`, `b1 = 0x81`, `+0x400` until three `b7 == 0` in a row,
  at most 40 passes), phase 3 (`+0x800`, `+0x20`, `b5`, one-shot `0x0040`,
  repack, `- 0x80`, commit to `0x01<d>020 + r`, commit triad), teardown.
  **Deviation:** the slot-0 burst of phases 1–2 (`DES`, `CAS` payload
  `0x200`, 4× `RDC`, 3× `DES`) is not given as halfwords, so the 10-slot
  1D RDC burst at entry 200 (`037`) is used. Log tag `0x380 | rank`: passes,
  `b7` history, per dbyte `aa` after phase 2 and 3 and the committed value.
- RdDQS: unchanged `cmp_probe()` from `037` (rank 0, then stop).

## Procedure

`r82`: `tools/bench.sh build/uboot-k3_free_rxen_probe/spl/u-boot-spl-mkimage.bin`
over FDL. Probe table: `r82/cmp.txt`.

## Result

PMU0 only (the probe stops the run):

- `SequenceCtrl 0x100d` read back; DevInit, LPCA and RxEn `status = 0`.
- RxEn, both ranks identical:

  | dbyte | `aa` after phase 2 | `aa` after phase 3 | committed `0x01<d>020/021` |
  |---|---|---|---|
  | 0, 2, 3 | `0x143f` | `0x1820` | `0x0120` |
  | 1 | `0x0841` | `0x1420` | `0x00e0` |

  Phase 2 ends after **3 passes**: `b7 == 0` on every dbyte from the first
  pass (history `0xf8`), so no gate edge is searched. Phase 1 changes `aa`
  by itself (`0x0820` expected from the writes, `0x143f`/`0x0841` read):
  the hardware gate logic is active. The committed values are far from the
  `E1` range `0x044b..0x04fb`.
- RdDQS probe: unchanged from `037`: `0bc = 0x1ff`, all lanes fail at every
  tap, `b7 + b8 = 180` on dbyte 0 lane 0 (e.g. `0x74 + 0x40`).

## Conclusion

1. RxEn mode 0 runs to the end on the board (all one-shots complete,
   status 0), but `b7` gives no gate feedback in phase 2 with the
   substitute burst, and the committed gate (`0x0120`/`0x00e0`) is not a
   trained value: the RdDQS compare still sees a partial, random capture.
2. The contract's repack `v = (aa & 0x03ff) | ((aa >> 4) & 0x0fc0)` does
   not reproduce its own example (`aa ≈ 0x1311` → `E1` `0x04d1`): it gives
   `0x0311`. `((aa >> 8) << 6) | (aa & 0x3f)` gives `0x04d1`.
3. Blocked on the slot-0 RxEn burst halfwords and the repack (questions AG3,
   AG4).

## Documentation updated

- `docs/questions.md` — AG3, AG4 (answered in docsClean `e56f1e7`)
- `logsRefs/README.md` — entry `038`

## Follow-up: docsClean `e56f1e7`

AG3 and AG4 answered: the exact phase-1 (34 slots) and phase-2 (36 slots)
slot-0 bursts, `0x01<d>0aa` layout (coarse `[15:10]`, `[9:6] = 0`, fine
`[5:0]`; `+0x20` wraps to `+0x400`), the repack
`((aa >> 4) & 0x0fc0) + (aa & 0x03ff)` with `aa ≈ 0x4c11` on the reference
board, and in phase 2 `b7 + b8 = 8` beats per pass. The firmware now uses
these bursts (`acsm_pack_rxen_burst()`, unit-tested) and the wrap. Also from `e56f1e7`: the epilogue
restores `0x02f009 + pstate` from `0x020009 + pstate` saved before DevInit
(done).

### `r83` (documented bursts, same fragment)

Image and firmware hashes in `r83/inputs.sha256`; probe table `r83/cmp.txt`.
New log tag `0x390 | rank`: phase-1 `aa` per dbyte and, for dbyte 0, a bit
per phase-2 pass for `b7 != 0` (bits 0–15) and `b8 != 0` (bits 16–31).

- DevInit, LPCA, RxEn `status = 0`; both ranks give the same numbers.
- Phase 1 (hardware fine tracking): `aa = 0x0c21` on dbytes 0, 2, 3 (the
  reference gives e.g. `0x083a`/`0x0c10`), `0x001f` on dbyte 1.
- Phase 2: dbytes 0, 2, 3 read **`b7 != 0` and `b8 == 0` on every pass**
  (`0x0000ffff` for passes 0–15, history `0xff`) and stop at the 40-pass
  limit with `aa = 0xb002`; the reference alternates `b7`/`b8` between
  `0`/`8` and `8`/`0` and finds three `b7 == 0` at pass 12. Dbyte 1 reads
  `b7 == 0` from the first pass (history `0xf8`), `aa = 0x083e`.
- Phase 3: `aa = 0x0000` on dbytes 0, 2, 3 (committed `0x0000`), `0x181f` on
  dbyte 1 (committed `0x011f`). Not the `E1` range.
- RdDQS probe: still all lanes fail, `0bc = 0x1ff`; `b7 + b8` on dbyte 0
  lane 0 is now `120` (`0x39 + 0x3f`) instead of 180, constant over the
  taps.

So with the documented bursts not one beat matches the zero `RDC` pattern
on three dbytes at any of the 40 coarse positions. `SequenceCtrl = 0x100d`
skips WrLvl (WCK-to-CK leveling): the read data, clocked by WCK, may have
no valid timing reference. docsClean/07 lists the cold chain as
`DevInit → LPCA → WrLvl → RxEn → …`. Next: check `src/train/wrlvl.c`
against the current WrLvl contract and run `0x100f`.
