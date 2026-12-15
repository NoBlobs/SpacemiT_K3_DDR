<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 111 — AN12 WrLvl handoff and low-speed LPCA

2026-12-15, cold FDL, FT232, PMU0. Base 109 plus an12.patch.
Skipped r164. DevInit unchanged pending AN13. All four LPCA units
reported MR12=27, rc=0, 10 polls, clocks 0108/0006 (460).
Direct SRAM readback and ACSM completion do not prove DRAM acceptance.
WrLvl 0200/01d8/01ea/020a on both ranks. RxEn 0421/04a1/0423/0421,
17/14 passes. All 768 main-lane pairs matched r162 exactly. No tracking
of MR33/34. Diagnostic exit, SPL -110.
