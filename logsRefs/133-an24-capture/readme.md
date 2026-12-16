<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 133 — AN24 MRR trigger and independent RDC control

2026-12-16, cold FDL, FT232, PMU0, r192, base 2c63f31 plus diagnostic.patch.
DevInit, LPCA, WrLvl and RxEn passed. Intentional diagnostic stop after
both ranks. Tags follow 132. Phase 3 is a single Pattern 4 RDC after
restoration, with capture enabled. Both banks use a 300 ns settle.

Each MRR starts at pointer 63 and ends at 12 in both banks (384 lane
observations per bank). RDC starts at 12 and ends at 4 (64 per bank).
Freezing preserves the pointer. The six MRRs in each rank give identical
byte vectors for each bank and dbyte regardless of MA and polarity.
Primary is ff except R1 D1 (55 aa 55 aa aa aa aa aa). Secondary D0 is
40 bf 00 ff 5b 5a 01 4f on both ranks. RDC returns different vectors.
The trigger enables capture, but there is no verified ID or MRW readback.
