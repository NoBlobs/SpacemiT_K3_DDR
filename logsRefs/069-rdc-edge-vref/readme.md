<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 069 — Per-edge RDC Vref and delay grid

2026-12-14, r121, PMU0, cold FDL, FT232. Base 068 plus vref.patch.
min121.csv phases 0–3 use 2801 and 4e = 50/58/66/74 decimal.
Phases 4–7 use 1401 and 4f = 46/54/62/70. Each phase scans offsets
4..124 step 8, opposite edge at seed Vref and base+36. Tags 356/357
report shot, repeat, offset and Vref.

All 256 shots took 28 polls without monitored readback mismatches.
All 9216 samples had b7+b8 = 1024. No pass, b7 range 469–777 as in
068. This grid does not rule out a narrower window. Stage 3 diagnostic
exit ff, SPL -110. No PMU1 or memory test.
