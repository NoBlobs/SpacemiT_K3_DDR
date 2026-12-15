<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 058 — Calibration and pattern readback timing

2026-12-14, r108, PMU0, cold FDL, FT232, two ranks, 6400 MT/s,
0x100f. Base 057 plus readbacks.patch. All values below are hex.

Tags 368–36b sample 070061..64 before broadcast writes (all zero),
immediately after writing ffff, after the commit triad and after
02f0a0. All three post-write samples were ffff/007f/ffff/007f,
unchanged at launch (362/363). This does not prove field width.

| Dbyte | DevInit d2/d3/d4/d5 | RDC d2/d3/d4/d5 | Linear start |
|---|---|---|---|
| 0 | 41/85/c9/43 | 41/0/0/43 | 9f |
| 1 | 43/85/cb/44 | 43/0/0/44 | a0 |
| 2 | 41/84/c9/43 | 41/0/0/43 | 9f |
| 3 | 42/84/ca/44 | 42/0/0/43 | a0 |

DevInit DQCAL3 logs d0..4 before its pulse and d5 after. RDC tags
364/365 and 366/367 give dbyte and d0..5 before and after the pulse.
Both ranks identical, d0/d1 zero, k=2, no change across the pulse.
The AL1 d5 example resembles DevInit d4. Operand identity remains open.

WrLvl locked on shot 5, RxEn f/f. Tags 37a/b report 18432 inner
checks per rank, zero mismatches and zero passing lane samples.
Diagnostic exit ff, SPL -110. No memory test.
