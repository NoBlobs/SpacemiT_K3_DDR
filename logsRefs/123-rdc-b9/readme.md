<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 123 — RDC capture enable and PG ordering

2026-12-15, cold FDL, FT232, PMU0. Base 122 plus arm.patch.
All 23 cold launches completed without SRAM mismatches. All four
RxEn units locked in 15 passes. R0 0453/0477/0471/0451 and
R1 0459/047b/0473/0451 are within AN4.
Four 490 records confirmed b9/ba = 1/1, 70060/65 = 0085/01ff.
All 768 main-lane pairs totaled 1024 and matched r177 exactly.
MR33/34 ff,00,ff did not invert counts at fixed PG reference.
This fixed-delay control does not measure an eye or establish what
b9 reads after an 00ff write. Diagnostic exit, SPL -110.
