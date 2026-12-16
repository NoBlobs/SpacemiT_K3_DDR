<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 128 — AN21 pre-launch snapshot

2026-12-16, cold FDL, FT232, PMU0, r187, SequenceCtrl 0x100f.
Base 51a6f0c plus r187.patch. Both ACSM bounds were set before sampling.
The trace adds mailbox time before the first launch.

Tag 4a0 reports 020015 = 0 instead of AN21's 1. Other sampled routing,
mode and comparator controls match. All 72 pattern words match (4a2).
The saved board swizzle (4a6) and active map (4a4) are both 0..7.
R0 rising minima remain 510/512/510/510 at all four Vrefs, zero invalid
samples. No window. SPL -110. Chapter 07 gives MR1=b0 and MR10=58,
while AN17/21 assume MR1=58. The discrepancy is not proof of causality.
