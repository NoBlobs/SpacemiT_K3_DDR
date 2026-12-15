<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 071 — Constant RDC reception control, invalid PG setup

2026-12-14, r123, PMU0, cold FDL, FT232. Base 070 plus constant.patch.
Per rank request MR31/32 = 00, MR33/34 = 00, ff, 00 in four-shot
blocks. Broadcast zero to 07f024..2b, then write 07f060 = 0085.
Tags 350/351 report shot, nonzero PG words, polls, repeat.
Tags 352/353 report (shot << 16) | dbyte and nine b7/b8 pairs.

All 24 launches took 28 polls with repeat 15. All 768 main lane
samples summed to 2048, but 64 of 72 PG words read nonzero before
every launch. Lane identities were not logged. The fixed-zero premise
failed, so this run cannot establish DRAM reception. Diagnostic exit
ff, SPL -110. No PMU1 or memory test. Retry with direct writes.
