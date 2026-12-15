<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 103 — Per-edge constant-pattern control after AN10

2026-12-15, cold FDL, FT232, PMU0. Base 102 plus edges.patch.
Skipped r155 after docsClean 4573817 confirmed the r151 live CSRs.
r156 aborts on RxEn direct SRAM mismatch. All four closing bursts
completed (3e5, 0d58, three polls). This does not prove DRAM acceptance.
Both ranks retained 0421/04e1/045f/0421 and A/B pass counts 18/15.

At base + 36, each 4-shot block uses PG zero then ones, rising then
falling per reference. MR33/34 alternate ff, 00, ff across the blocks.
All 768 main-lane pairs total 1024 instead of 2048. D0/2/3 lane 0
reported b7 771/253 for zero/ones on both edges regardless of MRW.
D1 lane 0 settled to 0/1024. No evidence of pattern tracking.
This control cannot establish an eye. Expected diagnostic exit, SPL -110.
