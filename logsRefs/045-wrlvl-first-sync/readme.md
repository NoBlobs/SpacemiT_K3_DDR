<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 045 — Clear 020042/44 before first sync

2026-12-12, r95. PMU0, cold FDL, 6400 MT/s, two ranks, 0x100f.
Same build as 044 plus clear.patch. The sole change clears 020042 then
020044 before the first opening sync. Tags 3d0/3d4 confirmed both zero
instead of 0108/2. Direct 01000a still read zero at first sync.

| Active dbytes | r94 final Part A | r95 after nine bursts | r95 final Part A |
|---|---|---|---|
| A0 | 3408/3408 | 2008/1c18 | 2002/1c18 |
| B0 | 1c2a/200a | 1c28/2008 | 1c2a/200a |
| A1 | 2000/1c18 | 1c38/1c18 | 2000/1c18 |
| B1 | 1c2c/200a | 1c28/2008 | 1c2a/200a |

All four units differentiated in this boot. The paired change does
not isolate either register. Part B still had b7/b8 = 10/0 for all 11
steps on active dbytes, no locks. 02003f read 1014 throughout A/B
(reference 101c). WrLvl status 3, RxEn masks f/f. RDC 188/18/28 polls,
no usable window. Diagnostic stage 3 failed by design, SPL -110.
