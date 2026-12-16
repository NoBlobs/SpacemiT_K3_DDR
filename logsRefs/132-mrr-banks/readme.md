<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 132 — Both RX FIFO banks across MRR and freeze

2026-12-16, cold FDL, FT232, PMU0, r191, base 12bcf49 plus diagnostic.patch.
DevInit, LPCA, WrLvl and RxEn passed. Diagnostic exit after both ranks.
The 12 reads cover MR5, MR8 and MR33/34 after zero and one pattern writes.
Keys encode rank, pattern phase, MR and dbyte, most significant byte first.

Tags 4b2/3 before launch, 4b4/5 after done before restoring 01f00a,
4b6/7 after freeze. Each tag has 48 records of eight packed lane values.
All 2304 values are fc000000 (70 or 71 = fc00, 73 or 74 = 0000).
Tags 4b0/1 report eight sampled bytes per bank per record. All 768
are zero. No pointer change was visible between snapshots. This cannot
exclude transient activity or establish that MRWs were rejected.
