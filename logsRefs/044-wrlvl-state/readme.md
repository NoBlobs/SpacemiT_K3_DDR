<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 044 — WrLvl launch state, r94

2026-12-12, PMU0, cold FDL, 6400 MT/s, two ranks, 0x100f. Same build
as 043 plus trace.patch. Samples taken after loading slots, before
calling acsm_run_oneshot. Transmission deferred until all units finish.
Tags 3d0–3, 3d4–7, 3d8–b cover sync, first A and first B respectively.
Low two bits identify A0, A1, B0, B1. Execution order A0, B0, A1, B1.

| Phase | 01000a | 02003d/e/f | 020041/42/44 | 070060/65 |
|---|---|---|---|---|
| Sync A0 | 0 | 1004/1004/0414 | 0/0108/2 | 0/0 |
| Sync others | 1 | 1004/1004/0414 | 0/0/0 | 1/01ff |
| A A0 | 0 | 1004/1004/1014 | 1/0108/2 | 1/01ff |
| A others | 0 | 1004/1004/1014 | 1/0/0 | 1/01ff |
| B all | 0 | 0402/0402/1014 | 1/0188/2 | 1/01ff |

A0 went from 2408/2408 to 3408/3408 (503f/503f in r93). B0, A1,
B1 ended at 1c2a/200a, 2000/1c18, 1c2c/200a as before. All four
lock masks zero, b7/b8 10/0 throughout. RxEn masks f/f. R0 probe
188/18/28 polls, no valid window. Diagnostic exit, SPL -110.

Compared with b8c0866, A0 inherits the DevInit 42/44 pair and has
01000a zero at sync. All units have 1014 instead of 101c in 3f during
A/B. Test clearing 42/44 alone before first sync, keeping the trace.
