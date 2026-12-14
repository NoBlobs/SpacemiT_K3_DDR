<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 047 — Repeat r95 after reverting bit 3

2026-12-14, r97, PMU0, cold FDL, FT232, two ranks, 6400 MT/s, 0x100f.
Before the RxEn status fix. IMEM and DMEM SHA256 match 045. The rebuilt
SPL hash differs. Part A final A0 2002/1c18, B0 1c2a/200a, A1 2000/1c1a,
B1 1c2c/200a. All 44 Part B steps still read 10/0 on active dbytes.

RxEn masks f/f after 16 passes each, as in r95. R0 lost dbyte 0 only
in r96 (e/f). One variant run cannot establish causality. RDC polls
188/18/28, no valid window. Diagnostic exit ff and SPL -110.
