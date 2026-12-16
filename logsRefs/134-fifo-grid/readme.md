<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 134 — Full Rx-FIFO grid

2026-12-16, FDL, PMU0, r193, base ad3cec0 plus diagnostic.patch.
DevInit, LPCA, WrLvl and RxEn passed. Diagnostic 3 stops intentionally
after both ranks (SPL -110). No RdDQS eye scan ran.

Tags 4b8 and 4b9 report primary and secondary bank respectively.
The key encodes rank in bits 31:24, command in 23:8 and dbyte in 7:0.
The next word gives the absolute start position. Unpack the remaining
words low byte first. Commands 005/008 are MR5/MR8, 121/122 and 221/222
are MR33/MR34 after 00 and ff respectively, and 300 is RDC.

All 7168 bytes were present (2 banks × 2 ranks × 4 dbytes × 64 positions
× 7 commands). Both banks repeated 63→12 for MRR and 12→4 for RDC.
Freeze preserved all pointers. Primary positions 4–11 matched r192.
Only primary R1 D1 positions 0–1 varied among MRRs (aa 55 for MR5,
00 00 for all others). RDC differed from MR5 at 48 primary locations.
Secondary was invariant across all seven commands within this boot.

Neither MR33 nor MR34 changed at any of the 1024 locations when switching
polarity. Selecting a different position alone cannot recover a polarity
response under this decoding. MRW acceptance remains unresolved pending AN25.
