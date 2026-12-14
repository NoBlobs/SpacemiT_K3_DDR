<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 056 — Combined RDC sweep and inner readback

2026-12-14, r106, cold FDL, PMU0, FT232, 6400 MT/s, 0x100f.
Base 055 plus grid.patch. WrLvl locked on shot 5 for all four units.
RxEn f/f after 18 passes. Each rank used a 16 by 16 grid. Outer
4e and 4f moved together from 0 to 120 by 8. Inner 10/12 (R0) or
11/13 (R1) moved together from 0100 to 0178 by 8. The upper half of
the first word after tag 372/373 encodes outer then inner index bytes.

| Rank | Inner reads | Mismatch | b7 range | b8 range |
|---|---:|---:|---|---|
| 0 | 18432 | 0 | 434–544 | 480–590 |
| 1 | 18432 | 0 | 435–548 | 476–589 |

Tags 37a/b give checks, mismatches, passes and idle zero-error samples.
Tags 37c/d give dbyte/lane and counter extrema. Every launch took 28
polls. All four dbytes reported reception and failure masks 01ff at
every point. Readback confirms register contents only. This grid
does not test independent edge delays or all intermediate values.
Diagnostic exit ff, SPL -110. No PMU1 validation or memory test.
