<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 119 — Restore the pre-reset flush

2026-12-15, cold FDL, FT232, PMU0. Base 118 plus flush.patch.
Step 6.1 completed in one poll. Tag 480 confirmed the post-reset
two-slot flush completed in five polls with no readback mismatch.
Tag 481 unit 0 reported 18 immediate SRAM mismatches among 32 halfwords
before MR28. 20041/2a read 0/1. No MR28 launch, no ZQ or training.
Stage 0 failed, SPL -110.
