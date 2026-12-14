<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 053 — First full WrLvl lock on PMU0

2026-12-14, r103, cold FDL, FT232, two ranks, 6400 MT/s, 0x100f.
Base 052 plus wrlvl.patch, docsClean 5abb35f. Corrected the two MR18
blocks, WCK toggles, capture and terminators, rank-one Part A markers,
02003f source and five-write sticky clear. The joint test cannot isolate
one change as causal. Host tests compare every slot for both ranks.

| Unit | Final Part A | Final WrLvl | Lock mask |
|---|---|---|---|
| A0 | 2000/1c18 | 0200/0218 | 3 |
| B0 | 1c2a/200a | 022a/020a | c |
| A1 | 1c3e/1c18 | 023e/0218 | 3 |
| B1 | 1c2a/200a | 022a/020a | c |

All active lane-zero b7/b8 readings changed from 10/0 on shots 1–4
to 0/10 on shot 5. 02003f read 101c throughout A/B. WrLvl status 0.
Final delays below E1 comparison range 0258–0280. RxEn f/f after
18 passes on both ranks, status 0. RDC polls 243/18/28. All 64 R0
18-slot taps returned 1ff reception and 1ff failure on every dbyte.
Diagnostic exit ff, SPL -110. No PMU1 validation or memory test.
