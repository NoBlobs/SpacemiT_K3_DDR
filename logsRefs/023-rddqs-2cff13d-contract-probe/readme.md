<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
<!-- Copyright (C) 2026 Thalles Campagnani -->
# 023 — RdDQS with the docsClean `2cff13d` comparator contract, after quickboot

- **Date:** 2026-12-06
- **Goal:** Check whether the corrected comparator arming makes `0x01<d><l>b7` report failures.
- **Hypothesis / docsClean claim tested:** `docsClean/07` @ `2cff13d`, "exact ordered sequence for one RdDQS candidate": `0x01<d>fb5 = (vref << 10) | 0x0001` arms `b7` (bit 14 not set on K3); 5-write initial clear of `0x01f0bb`; `0x01f0b9 = 0x01f0ba = 0`; `0x01f001 = 0` and `MR46 = 0` for the 8-lane sweep; no `MR31`–`MR34` writes for `Pattern = 0`.
- **FSBL:** `r35/k3_freefw_qb_e1_probe.config` (envelope E1, host-assisted quickboot, then a second PMU run with `SequenceCtrl = 0x0008`), FSBL sha256 in `r35/FSBL.sha256`
- **Configuration:** 6400 MT/s, 2 ranks, `/dev/ttyUSB1`

## Procedure

Firmware changes in `src/train/rddqs.c`:
- `rddqs_arm()`: `b9 = ba = 0`, `0x01<d>fb5 = (8 << 10) | 1` on all four dbytes, 5-write clear `0x01f0bb = 0 → 0x1ff → 0x3ff → 0x1ff → 0`;
- no `MR31`–`MR34` / `MR46` bursts, `0x01f001 = 0`; teardown adds `0x01ffb5 = 0`, no `MR46` write;
- results read from `0x01<d><l>b7` (lanes 0..7), not `0x01<d>0bc`;
- temporary probe `0x340` on rank 0, before the 1D sweep: `0x01<d>f4e` (all four dbytes, all lanes) = 0, 6, …, 126 (`0x4f` kept at the trained value), one burst (entries 200..219, `0x020027 = 0x000f`) per point, then the fail mask of lanes 0..8 of each dbyte (`b7 ≠ 0`) and raw `0x0100b7`; trained `0x4e` restored afterwards.

The DRAM is known to work in this state (`019`: 10 of 10 clean boots), and
`015` measured read windows of ~100 taps for `0x4e`, so taps near 0 and 126
are outside the window for most bits.

## Result

PMU0 (`r35/serial.log`):

| Frame | Result |
|---|---|
| `0x340`, taps 0..126 | fail masks `0` on all dbytes and lanes; raw `0x0100b7 = 0` at every tap |
| `0x300` / `0x301` (2D pick, rank 0, dbyte 0, lane 0) | `d = 0x3f, v = 0x1f, dm = 0x3f, vm = 0x1f`: the whole 64 × 64 plane passes, the picker takes the centre |
| stage 3 | `status = 0`, ~3.5 s, probe run ended `0x0` |

The SPL stopped after the PMU0 post-restore (no PMU1 run, no memtest) until
the 120 s capture timeout.

## Conclusion

1. **Refuted:** the `2cff13d` contract does not arm the compare on our board.
   `b7` stays `0` at every `0x4e` tap, including taps known to be outside the
   read window.
2. With `b7` constant, RdDQS "passes" with a flat eye; the stage must reject a
   contour with no failing point (sanity check: an eye with no edges is not a
   measurement).
3. Next: the CSR snapshot diff of the plan (Fase A), and question AB4 to
   docsClean.

## Documentation updated

- `logsRefs/README.md` — entry `023`
- `docs/questions.md` — AB4
