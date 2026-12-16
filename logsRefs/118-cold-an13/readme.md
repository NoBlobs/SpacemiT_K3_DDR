<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 118 — Cold AN13 first trial

2026-12-15, cold FDL, FT232, PMU0. Base 116 plus an13.patch.
The last DevInit state was 61 with MemResetL at 2. Stage 0 returned
TRAIN_FAIL before 6.2. The direct pre-reset flush returns the same
error for SRAM mismatch and ACSM timeout. No tags 480–486, no training.
SPL -110. This run did not exercise the post-reset AN13 batches.
