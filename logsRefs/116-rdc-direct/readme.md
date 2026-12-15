<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 116 — Direct SRAM loads for Pattern 4

2026-12-15, cold FDL, FT232, PMU0. Base 115 plus direct.patch.
All four 470 records showed zero mismatches and 2002a/41/37 equal
to 1/0/041c. SRAM verification does not establish MRW acceptance.
RxEn R0 0453/0477/0473/0451 and R1 0459/0477/0471/0451 matched AN4.
All 65536 lane measurements were complete with no Vref or tap mismatch.
All missing masks were ff. Minima matched r169 except D1 R1 falling
at Vref index 0 (506 vs 504). Diagnostic exit, SPL -110.
