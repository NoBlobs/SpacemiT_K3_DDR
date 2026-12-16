<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 131 — AN23 primary FIFO

2026-12-16, cold FDL, FT232, PMU0, r190, base 12bcf49 plus diagnostic.patch.
DevInit, LPCA, WrLvl and RxEn passed. The probe intentionally ends stage 3
with failure after the captures. Both ranks completed six MRRs each.
MR5, MR8 and MR33/34 after 00 then ff all returned zero on D0–D3
at all eight offsets (384 bytes, tag 4b0). Every sampled post-freeze
pointer was 63 (tag 4b1). The delay was 120 ticks at 400 MHz.
The key encodes rank, phase, MR and dbyte from high to low byte.
Without a valid ID control, MRW acceptance remains unknown.
