<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
<!-- Copyright (C) 2026 Thalles Campagnani -->
# 041 — WrLvl Part A: state inherited from a previous Part B (cold, 0x100f)

- **Date:** 2026-12-08
- **Goal:** find why WrLvl Part A tracked on one unit in `040` `r87`
  (ChA R1: `0x2000` → `0x1c38`/`0x1c18`) and runs away to `0x503f` on all
  units with the full docsClean `6c727d2` sequence (`040` `r88`).
- **docsClean claim tested:** `07-training-behavior.md` @ `6c727d2`, WrLvl
  per-unit sequence.
- **Firmware:** this tree with a temporary per-unit variant just before
  Part A (removed afterwards); hashes in `inputs.sha256`.
- **U-Boot:** fragment `k3_free_wrlvl_probe.config` (`SequenceCtrl = 0x100f`).
- **Configuration:** 6400 MT/s, 2 ranks, cold boot over FDL, FT232 console.

## Hypothesis

In `r87` ChA R1 was the only unit that ran right after a Part B without a
restore in between, so it inherited `0x02003d/3e = 0x0402` and
`0x01ffbf = 0`. Variants in `r89`, set before the Part A MRW:

| unit | variant |
|---|---|
| ChA R0 | `0x02003d/3e = 0x0402` |
| ChA R1 | `0x01ffbf = 0` |
| ChB R0 | both |
| ChB R1 | none (control) |

## Result

All four units: `0x2408` after the 9-burst one-shot and `0x503f` at the
end (identical to `r88`); Part B `b7 = 0x0010`, `b8 = 0` on every step;
RxEn and the RdDQS probe as in `r88`.

## Conclusion

Neither `0x02003d/3e` nor `0x01ffbf` explains the tracking of `r87`. What
else differed for `r87` ChA R1 (from the `r87` code): `0x02007a = 0` (both
channels, no gating), no restore and no `MR18` restore between units, so
the other rank (rank 0) still held the `MR18 = 0x80` written at the end of
the previous Part B burst, while the target rank got `MR18 = 0x4d`
(without bit 7). Asked as AK1; the variant code was removed.

## Follow-up `r90`: the other rank's `MR18` (AK1, item 1)

Temporary variants before the Part A MRW (removed afterwards; hashes in
`r90/inputs.sha256`), with the other rank's `MR18` sent back to its shadow
in the unit epilogue:

| unit | other rank | target rank | `0x02007a` |
|---|---|---|---|
| ChA R0 | `0x80` | `0xcd` | `0x00f0` |
| ChA R1 | `0x80` | `0x4d` | `0x00f0` |
| ChB R0 | `0x80` | `0x4d` | `0` (as `r87`) |
| ChB R1 | contract | `0xcd` | `0x000f` |

Result: identical to `r88`/`r89` on all four units (`0x2408` → `0x503f`,
Part B `b7 = 0x0010`). The other rank's `MR18` and the target's bit 7 do
not explain `r87` either. The `r87` ChA R1 values (`0x1c38`/`0x1c18`, then
`0x2000`/`0x1c1a`) did not converge either and may have been noise. No
more variants until docsClean answers AK1.

## Documentation updated

- `docs/questions.md` — AK1
- `logsRefs/README.md` — entry `041`
