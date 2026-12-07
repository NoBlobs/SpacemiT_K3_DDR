<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
<!-- Copyright (C) 2026 Thalles Campagnani -->
# 024 — CSR snapshot diff: good vs. bad read delay after one training burst

- **Date:** 2026-12-06
- **Goal:** Find any CSR that reports a failing read, since `0x01<d><l>b7` never does (`023`).
- **Hypothesis tested:** some register in groups `0x01`, `0x07` or `0x02` holds the real transfer-and-compare result.
- **FSBL:** `k3_freefw_qb_e1_probe.config` (as `023`), FSBL sha256 in `r36/FSBL.sha256`
- **Configuration:** 6400 MT/s, 2 ranks, `/dev/ttyUSB1`

## Procedure

After the host-assisted quickboot (working DRAM), PMU0 runs RdDQS with the
`2cff13d` arming (`023`) and, on rank 0, the temporary `csrdiff_probe()` in
`src/train/rddqs.c`:

1. sticky clear, one entry-200 burst (`0x020027 = 0xf`) with the trained
   `0x4e`/`0x4f`, then read 5632 CSRs: group `0x01` dbyte 0 lanes 0..8
   (offsets `0x00..0xff`), group `0x07` lanes 0..8 (`0x00..0xff`), group `0x02`
   `0x000..0x3ff` → snapshot;
2. sticky clear, second good burst; registers that differ are marked noisy;
3. for `0x4e = 0x4f = 0`, then `= 126`, on all four dbytes: sticky clear,
   burst, compare every non-noisy register with the snapshot (`0x341` per
   difference, `0x342` count), restore the trained delays;
4. stage returns failure (stops the run).

## Result

| Frame | Meaning | Value |
|---|---|---|
| `0x342` 0 / 1 | snapshot of 5632 (`0x1600`) registers done | — |
| `0x342` 2 | noisy registers between two good bursts | **4**: `0x70061 = 0x51f6`, `0x70062 = 0x54`, `0x70063 = 0x51f6`, `0x70064 = 0x54` (pattern generator state) |
| `0x342` 3 | differences with `0x4e = 0x4f = 0` | **0** |
| `0x342` 4 | differences with `0x4e = 0x4f = 126` | **0** |

No bus hang while reading the three ranges.

## Conclusion

1. **Confirmed:** the burst runs and advances the pattern generator
   (`0x70061..64` change on every burst).
2. **Refuted:** no register of group `0x01` (dbyte 0), `0x07` or `0x02`
   depends on whether the read delays are inside or outside the read window.
   Either the compare result lives in another group, or the burst does not
   capture read data at all (commands not reaching the pads, or read capture
   not enabled during ACSM bursts).
3. Next candidates: snapshot the other groups (`0x00`, `0x03`, `0x04`, `0x09`,
   `0x0c`, `0x0d`); prove whether the ACSM burst reaches the DRAM with a
   command whose effect the CPU can see afterwards; otherwise move to the
   software-training plan (Fase P).

## Documentation updated

- `logsRefs/README.md` — entry `024`
