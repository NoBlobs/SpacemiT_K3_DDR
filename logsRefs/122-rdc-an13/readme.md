<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 122 — Constant-pattern control after AN13

2026-12-15, cold FDL, FT232, PMU0. Base 121 plus control.patch.
All 23 cold launches completed without SRAM mismatches. RxEn locked
in 15 passes per unit. R0 0455/0477/0471/0451, R1 0459/0477/0471/0451.
All 768 main-lane pairs matched r168 exactly and totaled 1024.
D0/2/3 gave 771/253 and D1 settled at 0/1024, independent of MR33/34.
No eye scan. Diagnostic exit, SPL -110.
