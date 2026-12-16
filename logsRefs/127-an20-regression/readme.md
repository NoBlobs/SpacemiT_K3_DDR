<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 127 — Phase C regression after AN20

2026-12-16, cold FDL, FT232, PMU0, r186, SequenceCtrl 0x100f.
DevInit, LPCA, WrLvl and RxEn passed. The R0 rising RdDQS scan repeated
the 510/512/510/510 minima of experiment 126 on all four Vref rows,
with zero invalid samples. Stage 3 failed and SPL reported -110.
The optional PHY DCA and DRAM DFE stages were disabled.
