<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
<!-- Copyright (C) 2026 Thalles Campagnani -->
# 034 — Free quickboot from the training result saved in the SPI NOR

- **Date:** 2026-12-07
- **Goal:** Quickboot with the training result read from the SPI NOR flash
  at run time, instead of a copy linked into the SPL (`027`).
- **docsClean claim tested:** `16-flash-build-and-recovery.md`, SPI NOR
  layout: the `0x9800`-byte `DDRT` envelope is kept at `bootinfo + 0x10000`.
- **Firmware:** free training firmware built by the U-Boot build from
  `src/` (`SPL_SPACEMIT_K3_DDR_FW_BUILD`), `imem`/`dmem` SHA-256 in
  `inputs.sha256` (same bytes as `build/train/train.*.bin`)
- **U-Boot:** `U-Boot/u-boot-upstream` at `3257d2b37be` + community series +
  `patches-ddr`, `-ufs`, `-usb`, `-video` + `patches-experimental` (this
  change: `SPL_K3_DDR_QB_SPI`), fragment `k3_freeqb_spi.config`; images in
  `inputs.sha256`
- **Configuration:** 6400 MT/s, 2 ranks, `/dev/ttyUSB1`

## Change

`SPL_K3_DDR_QB_SPI` (with `SPL_K3_DDR_QB_SPI_OFFSET`, default `0x10000`):
before any DDR access the SPL probes the SPI NOR, reads the 128-byte
header, computes the CRC-32 of `[0x08, 0x9800)` in 512-byte chunks and
checks the magic `DDRT` and the rank count against the part. Each
controller's record (`0x49a4` bytes) is then read into a buffer from the
early malloc pool (SRAM) just before that controller's quickboot. The SPL
only reads the flash. After both controllers, the memory test runs (now
with D-cache flush/invalidate) and the SPL halts on errors, otherwise it
continues to SPL USB fastboot. SPL size 241585 B: with the envelope no
longer linked in, SPL fastboot and quickboot fit the community 256 KiB
layout.

## Procedure

1. `r74`: `tools/bench.sh build/uboot-k3_freeqb_spi/spl/u-boot-spl-mkimage.bin`
   over FDL, without writing anything to the SPI first (a read-only check
   of what `0x10000` holds; the SPL stops before DDR init when there is no
   valid envelope). Log `r74/spl-serial.log`.
2. Same boot: `u-boot.itb` staged over SPL fastboot; at the U-Boot prompt
   `sf probe`, `sf read 0x110000000 0x10000 0x9800`, `crc32` and `md.b` of
   the envelope; the dump was turned back into a binary and checked against
   its own CRC (backup kept outside the repository). Log
   `r74/uboot-serial.log` (the dump itself is omitted).

3. `r75` (write authorized by the user): `write_e1.py`. USB chain to
   U-Boot proper (quickboot from the envelope then in the SPI), read of
   `0x10000..0x1a000` (10 erase sectors: CRC `d4cf6d48`, envelope CRC
   `c17f785f`, the last `0x800` bytes all `0xff`), then
   `setenv fastboot_raw_partition_ddrt "0x10000 0xa000"`, `fastboot usb 0`
   and `fastboot flash ddrt e1-region.bin` (E1 + the original `0xff` tail),
   Ctrl-C, read back. U-Boot `reset` afterwards printed nothing and the
   BootROM did not come back in FDL: a power cycle is needed. Log
   `r75/serial.log`.
4. `r76`: power cycle into FDL, `R76_ONLY=1 write_e1.py …`: the same USB
   chain, quickboot from `E1` in the SPI. Log `r76/serial.log`.

## Result

- The SPI already holds a valid envelope: `CRC c17f785f ok`, 2 ranks,
  6400 MT/s. It is neither `E1` (`0xfa1e9f98`) nor the SPI capture of
  `docsClean/appendix-reference-envelope.md` (`0x0f7e240d`): a later
  training result saved by the SpacemiT U-Boot on this board (4686 bytes
  differ from `E1`; the tail `0x93c8..0x97ff` is not zero, as in that raw
  capture). Its SHA-256 is in `inputs.sha256`.
- Quickboot from it, both controllers: PMU run `0`, all phypara entries
  written (`k=5170`), ACSM read-back `0 of 4096 differ`; live
  `0x2004e = 0x0c/0x0d`, `0x2000a = 0x83/0x82`, as in `027`.
- `memtest: 0 errors in 2097152 words, 0 unstable on re-read` (16 GiB,
  64 blocks); 1.7 s from the BootROM hand-over to the end of the test.
- `u-boot.itb` over SPL fastboot: U-Boot proper prompt, `DRAM: 16 GiB`.
  `crc32` of the envelope in U-Boot gives `c17f785f` as well.

- `r75`: flash written in 0.575 s; read back: region CRC `8b3f1811` =
  image, envelope CRC `fa1e9f98` = `E1`. The SPI now holds `E1` at
  `bootinfo + 0x10000`.
- `r76`: `QB envelope: SPI NOR w25q64dw at 10000, CRC fa1e9f98 ok`, 2 ranks,
  6400 MT/s; PMU runs `0` on both controllers, ACSM read-back `0 of 4096
  differ`; live `0x2000a = 0x87/0x85`, `0x2004e = 0x0c/0x0d` (the `E1`
  values of `027`); `memtest: 0 errors in 2097152 words, 0 unstable`;
  U-Boot proper prompt, `DRAM: 16 GiB`.

## Conclusion

1. **Confirmed:** the free firmware quickboots from a training result read
   from the SPI NOR at `bootinfo + 0x10000` (`docsClean/16`), with the CRC
   checked by the SPL, and the full chain reaches U-Boot proper. No
   envelope is linked into the SPL.
2. The envelope used in this run was produced by the SpacemiT software, not
   published through `docsClean`; it is training data, not code, and the
   PMU ran the free firmware. `E1` (from `docsClean`) was written to
   `0x10000` by hand from U-Boot proper (`r75`), so that the reference data
   of the project comes from the specification; the quickboot from it
   works (`r76`).
3. One boot per envelope so far; the 10-boot criterion of `019` is still
   to run. Nothing writes the envelope automatically yet: that comes with
   the free training (U-Boot proper saving the result as
   `save_ddr_training_info()` does in the SpacemiT software).
4. U-Boot `reset` does not bring the BootROM back to FDL: every run still
   needs a power cycle.

## Documentation updated

- `docs/uboot-spl/quickboot-host.rst`, `docs/uboot-spl/integration.rst`
- `logsRefs/README.md` — entry `034`
