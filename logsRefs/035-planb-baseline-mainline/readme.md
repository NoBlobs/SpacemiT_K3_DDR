<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
<!-- Copyright (C) 2026 Thalles Campagnani -->
# 035 — Plan B baseline on mainline U-Boot (DevInit + LPCA only)

- **Date:** 2026-12-07
- **Goal:** Repeat `025` (plan B step 1) on mainline U-Boot with the plan B
  hooks ported to `patches-experimental`, as the base for the RxEn sweep.
- **docsClean claim tested:** `06-full-initialization.md`, "Hardware window
  restriction on DMEM": host stores to the message block after the
  pre-training phase are ignored.
- **Firmware:** free training firmware built by the U-Boot build from
  `src/` (same bytes as `build/train/train.*.bin`), SHA-256 in
  `inputs.sha256`
- **U-Boot:** `U-Boot/u-boot-upstream` at `3257d2b37be` + community series +
  `patches-ddr`, `-ufs`, `-usb`, `-video` + `patches-experimental`
  (`SPL_K3_DDR_FREE_SEQ_CTRL=0x1001`, `SPL_K3_DDR_FREE_VERIFY`,
  `SPL_K3_DDR_PMU_MBOX_LOG`), fragment `k3_free_planb.config`; the `r79`
  image SHA-256 is in `inputs.sha256` (the `r77`/`r78` images were rebuilt
  since; their hashes are in `rNN/FSBL.sha256`)
- **Configuration:** 6400 MT/s, 2 ranks, `/dev/ttyUSB1`

## Procedure

`tools/bench.sh build/uboot-k3_free_planb/spl/u-boot-spl-mkimage.bin rNN …`
over FDL, one power cycle per run. Only the way the SPL writes
`SequenceCtrl` (DMEM index `0x58008`, after the pre-training table and the
firmware DMEM image) changed between runs:

| Run | `SequenceCtrl` write | SPL read-back |
|---|---|---|
| `r77` | one store to `0x58008` | (not printed) |
| `r78` | `0xd0000 = 0`, then one store to `0x58008` | `0x125f` |
| `r79` | read the table's message block (`0xa0` halfwords), change word 8, `0xd0000 = 0`, write the whole block back in increasing order from `0x58000` (as the quickboot path) | `0x1001` |

## Result

- `r77`, `r78`: the store is dropped; the PMU runs the table's `0x125f`:
  DevInit and LPCA `status = 0`, WrLvl and RxEn `status = 0` (pre-training
  fallback, no window), RdDQS `status = 1`, major `0xff`; the SPL reports
  `channel 0 PHY training failed: -110` (it waits for `0x07`, `0xff` only
  ends the stage loop after the bounded wait).
- `r79`: `SequenceCtrl 0x1001, read back 0x1001` on both PHYs; each PMU runs
  only stages 0 (DevInit) and 12 (LPCA), both `status = 0`, then `0x07`
  (~300 ms per PHY). The SPL applies the post-training table, enables both
  controllers and runs `k3_ddr_memtest()` (each pass flushed to DRAM, line
  invalidated before the re-read).
- Memory test, first 24 words of `0x102000000` (address pattern):
  - nothing written comes back; e.g. `+0x00` read `00000300`, re-read
    `80100600`; `+0x14` read `02840008`, re-read `02211a10`;
  - first reads repeat with a **64-byte period** (`+0x04`/`+0x44`
    `00430000`, `+0x0c`/`+0x4c` `00010000`, `+0x10`/`+0x50` `00850000`,
    `+0x14`/`+0x54` `02840008`), with a few bits different
    (`+0x00` `00000300` vs `+0x40` `00000000`, `+0x18` `02100000` vs
    `+0x58` `00100000`);
  - the re-read differs from the first read in almost every word;
  - set bits sit mostly in bits 16–23, bit 25 and bit 3; bytes 0, 1 and 3
    are mostly zero.
- After the 24th printed error the SPL prints nothing more (120 s; the test
  reads 4 MiB): a CPU read stalls the bus, as in `025`.

## Conclusion

1. **Confirmed** (`docsClean/06`): a single host store to the message block
   after the pre-training table is ignored, even after `0xd0000 = 0`. A
   rewrite of the whole block in increasing order from `0x58000` is
   accepted, which is what the quickboot path already did. Consistent with
   `025`, where the entry only worked when placed before the higher
   message-block offsets.
2. **Confirmed:** the plan B baseline of `025` reproduces on mainline: after
   free DevInit + LPCA the DDRC is up, CPU reads return DRAM-dependent but
   unstable data with a 64-byte period, writes do not land, and a bad read
   can stall the bus. Now the re-read is known to come from DRAM, not the
   D-cache.
3. Next (plan B step 2): sweep `0x01<d><l>24/25` (RxEn) from
   `k3_ddr_free_verify()` with a write-independent criterion (two reads of
   the same address equal), a bounded number of reads per point and a print
   before each point; first check that the PHY takes those writes with the
   DDRC active.

## Documentation updated

- `docs/uboot-spl/integration.rst` — `SPL_K3_DDR_FREE_SEQ_CTRL`
- `logsRefs/README.md` — entry `035`
