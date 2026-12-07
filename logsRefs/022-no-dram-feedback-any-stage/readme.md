<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
<!-- Copyright (C) 2026 Thalles Campagnani -->
# 022 — Comparator is pattern-independent; no stage gets feedback from the DRAM

- **Date:** 2026-12-06
- **Goal:** Find out what the RdDQS comparator sees on the DQ pins: compare `0x01<d>0bc` / `0x01<d><l>b7` with an all-zero and an all-ones pattern.
- **Hypothesis / docsClean claim tested:** `docsClean/07` (hardware transfer-and-compare), `docsClean/15` item 7 (pattern generator `0x07<l>024..2b` + `MR33/MR34`).
- **FSBL:** `configs/k3_freefw_verify.config`, firmware HEAD `1419ecd` (diagnostic `0x335` in `src/train/rddqs.c`), FSBL sha256 in `r34/FSBL.sha256`
- **Configuration:** 6400 MT/s, 2 ranks, `SequenceCtrl = 0x125f`, `/dev/ttyUSB1`

## Procedure

Run `r34` (`m5-full-125f-r34`). In `rddqs_1d()`, rank 0, before the sweep:
`0xb9 = 0xba = 0` (broadcast), `0x1000c = 0x98`, `0x10f26 = 0xc0`,
`0x10f4e = 0x10f4f = 0x38`, `0x10faa = 0x0800`; then twice:

1. all lanes `0x70<l>24..2b` = pattern, `0x7f065 = 0`, `MR33 = MR34` = pattern byte (both ranks);
2. clear `0x01f0bb = 0x03ff -> 0`;
3. one-shot ACSM entries 200..219 (WFF + RFF);
4. read `0x100bc`, `0x100b7`.

Pattern 1 = `0x0000` / `MR33/34 = 0x00`; pattern 2 = `0xffff` / `MR33/34 = 0xff`.

## Result

Identical on PMU0 and PMU1 (`r34/serial.log`, frames `S 0802`):

| Frame | Words | Meaning |
|---|---|---|
| `0x100` (WrLvl, rank 0, dbyte 0) | `found=0 orig2a=0x200 res=0x200 0x1000c=0` | **no write-leveling transition found**; pre-training value kept |
| `0x200` (RxEn, rank 0, dbyte 0, lane 0) | `best_l=0 best_r=-1 orig_aa=0 orig24=0x100` | **no receive-enable window found**; pre-training value kept |
| `0x315` | `0x70065=0 0x70024=0x5a3c 0x70124=0x5a3c` | pattern generator programmed |
| `0x335` | `bc_zero=0x1ff b7_zero=0 bc_ones=0x1ff b7_ones=0` | all 9 lanes flagged in `0xbc` for **both** patterns; `b7` never moves |

## Conclusion

1. **The `0xbc` result does not depend on the expected data.** If the DRAM
   returned any constant data, one of the two patterns would have matched.
   With `b9 = ba = 0` every lane, DMI included, is flagged for both, so the
   comparator is not seeing valid read data at all (or `0xbc` is not a
   data compare, see 021).
2. **WrLvl and RxEn report `status = 0` only because they fall back to the
   pre-training table** (`logsRefs/021`). Neither saw a single response from
   the DRAM: no DQ transition during write leveling, no DQS during the
   receive-enable sweep. The "pass" of 020/021 is not a training pass.
3. The fault is therefore upstream of RdDQS: the DRAM does not answer
   reads/leveling commands sent by our firmware after a cold DevInit
   (DRAM not initialised / wrong FSP / CA not reaching it / wrong read
   latency), or the PHY receive path is not enabled for training.
4. The stages must fail when no window is found instead of reporting
   `status = 0`, so this cannot hide again.

## Documentation updated

- `logsRefs/README.md` — entry `022`
- `docs/questions.md` — question AA1
