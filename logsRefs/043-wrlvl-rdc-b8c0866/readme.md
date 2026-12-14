<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 043 — WrLvl and RDC after b8c0866

2026-12-12, r93. Cold FDL, FT232, 6400 MT/s, two ranks, PMU0,
SequenceCtrl 0x100f. Base 5f2f616 plus firmware.patch, docsClean b8c0866,
U-Boot 8756eca9d5a with local experimental changes and the included
fragment. r92 timed out at USB stage without a serial trace. After a
power cycle the same SPL transferred and ran. No SPI writes.

| Unit | After nine bursts | End of Part A | Part B lock |
|---|---|---|---|
| A0 | 2408 / 2408 | 503f / 503f | 0 |
| B0 | 1c28 / 2008 | 1c2a / 200a | 0 |
| A1 | 1c38 / 1c18 | 2000 / 1c18 | 0 |
| B1 | 1c28 / 2008 | 1c2c / 200a | 0 |

Pairs are active dbytes in ascending order, hex. Both B units now
differentiate compared with r91. Multiple changes prevent attribution.
Active b7/b8 stayed 0010/0000 for all 11 steps. WrLvl status 3,
RxEn masks 0xf on both ranks.

| R0 diagnostic | Polls | RTC ticks | Received mask | Fail mask |
|---|---:|---:|---|---|
| 200–209, original residue | 188 | 4243 | 0 | 1ff |
| 200–209, verified zero at 210 | 18 | 503 | 0 | 0 |
| 200–217, RDC at 210 | 28 | 723 | 1ff | 1ff |

All 64 taps per sweep (0..126 step 2), all four dbytes. Tags 370–372
and 374–376 in r93/serial.log. No valid window. Zero failures without
reception cannot count as a pass. The probe deliberately stopped at
stage 3, status 1, major ff. SPL returned -110. No memory test.

Next capture first versus subsequent unit launch state and verify
Part B payload before accepting any training result.
