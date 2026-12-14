<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 046 — WrLvl 02003f bit 3

2026-12-12, PMU0, cold FDL, FT232, two ranks, 6400 MT/s, 0x100f.
Same build as 045 plus bit3.patch (removed after run). Tags 3d0–3
show 0414 at sync. All eight samples 3d4–b show 101c instead of 1014.

| Unit | r95 Part A | r96 Part A |
|---|---|---|
| A0 | 2002/1c18 | 2000/1c18 |
| B0 | 1c2a/200a | 1c2a/200a |
| A1 | 2000/1c18 | 2000/1c18 |
| B1 | 1c2a/200a | 1c2c/200a |

Active b7/b8 stayed 10/0 for all 44 Part B steps. No lock, status 3.
RxEn R0 tag 380 shows 0028000e (40 passes, dbyte 0 missing, 073f),
R1 mask f. Stage 2 still reported success. One boot does not establish
causality. RDC polls 306/18/28 vs 188/18/28 in r95. No valid window.
Diagnostic exit 0xff, SPL -110. Next repeat r95 before attributing
the RxEn change to bit 3. Full Part B payload remains unverified.
