<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
<!-- Copyright (C) 2026 Thalles Campagnani -->
# 037 — PHY compare comes alive with the d9daa53 contract (cold, DevInit + LPCA + RdDQS)

- **Date:** 2026-12-07
- **Goal:** Plan A gate: does the PHY transfer-and-compare (`0x01<d><l>b7`)
  respond once the firmware follows docsClean `d9daa53`/`34dc559`?
- **docsClean claim tested:** `07-training-behavior.md` @ `34dc559`, RdDQS
  "Critical hardware preconditions" (`0x01f0b9 = 0x01f0ba = 1`, routing
  `0x30084 = 1`, `0x01000a = 1`, `0x2006e = 1`, `0x20041 = 0`, …), the
  result registers `b7`/`b8`/`0bc`/`0bd`, the `0x01<d>00f = 0x1006` and
  `0x020011 = 0x000f` lifecycles.
- **Firmware:** this tree with the changes below; `imem`/`dmem` SHA-256 in
  `inputs.sha256`.
- **U-Boot:** mainline + series + `patches-experimental`, fragment
  `k3_free_cmp_probe.config` (`SequenceCtrl = 0x1009`, mailbox log).
- **Configuration:** 6400 MT/s, 2 ranks, cold boot over FDL, serial on the
  FT232 adapter (`/dev/serial/by-id/usb-FTDI_FT232R_USB_UART_A50285BI-if00-port0`).

## Firmware changes

- DevInit: the per-rank and broadcast `0x01<d>00f` latch pulses restore the
  value read before the pulse (`0x1006` stays, was `0x1004`);
  `0x01f00c/00d = 0x001e` at the end of DevInit (step not documented yet,
  question AF1); `0x2006e = 0` and the `Quickboot == 0` restores
  (`0x20011`, `0x01<r>0a3`, `0x20072/73`, `0x90808/13`) moved to a
  post-training epilogue (`devinit_epilogue()`), so `0x20011 = 0x000f`
  during the stages.
- RdDQS: `rddqs_arm()` follows the d9daa53 precondition list (above), and
  the pattern-generator state of `Pattern != 0`; the 1D pass writes the RDC
  pattern MRs (`MR33 = 0x3c`, `MR34 = 0x5a`, `MR31 = MR32 = 0`) and loads
  the 10-slot RDC burst at entry 200 through the gated SRAM write.
- `cmp_probe()` (temporary, replaces the experiment-024 probe): rank 0,
  `0x01<d>f4e` = 0..126 step 2 on all dbytes, one RDC one-shot per tap
  (`0x020027` from `BitTimeControl`), stream `0x370` per tap: polls,
  `b7` of dbyte 0 lane 0, and per dbyte the lanes with `b7 != 0`, `0bd`,
  `b8` (lane 0) and `0bc`. Then the run stops (`0xff`).

## Procedure

`r81`: `tools/bench.sh build/uboot-k3_free_cmp_probe/spl/u-boot-spl-mkimage.bin`
over FDL. (Earlier `r81` attempts had no log: after a host reboot the
console adapter moved from `/dev/ttyUSB1` to `/dev/ttyUSB0`; checked with
the `034` image, which still gives 0 memtest errors.) Decoded table:
`r81/cmp.txt`.

## Result

PMU0 only (the probe stops the run before PMU1):

- `SequenceCtrl 0x1009` read back; DevInit and LPCA `status = 0`, then
  RdDQS.
- Every one-shot completes in **18 polls** (10-slot RDC burst).
- **`0x01<d>0bc = 0x01ff`** on all four dbytes at every tap: by
  `fec7e62`, data was captured on all 9 lanes (with `b9 = ba = 1` and no
  data it reads `0`).
- **`b7` and `b8` are no longer 0**, but they are not the flags of
  `d9daa53` (`b7 = 0x0200` FAIL, `b8 = 0x0400` PASS): they read counts in
  `0x4d`–`0x66`, and **`b7 + b8 = 180` (`0xb4`) at every tap** for dbyte 0
  lane 0 (e.g. `0x55 + 0x5f`, `0x4e + 0x66`, `0x60 + 0x54`). Dbyte 1 lane 0
  `b8` is `90` or `97`.
- All nine lanes of every dbyte fail at every tap (`b7 != 0`,
  `0bd = 0x01ff`); the counts repeat with a period of about 32 taps
  (16 steps).

## Conclusion

1. **Confirmed:** with `b9 = ba = 1` and the d9daa53 enables, the PHY
   compare path is alive for the first time in this project: data is
   captured (`0bc = 0x1ff`) and `b7`/`b8`/`0bd` respond. The constant
   `b7 = 0` of experiments 017–024 was the old `b9 = ba = 0` contract.
2. **New:** `b7`/`b8` behave as fail/pass **counters** that sum to 180 per
   burst sequence, about half each: the captured data is uncorrelated with
   the expected RDC pattern at every read delay. This fits an untrained
   receive gate (`0x01<d>020/021` are still `0` at this point; RxEn did not
   run) and no write leveling.
3. Next: implement RxEn mode 0 as specified in `fec7e62` and run
   `SequenceCtrl = 0x100d` (DevInit + LPCA + RxEn + RdDQS) with the same
   probe; expected: `b7` drops to `0` (and `b8` to 180) inside a read
   window. Question AF5 asks docsClean about the counter meaning.

## Documentation updated

- `docs/questions.md` — AF5
- `logsRefs/README.md` — entry `037`
