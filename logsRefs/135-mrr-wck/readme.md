<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 135 — AN25 WCK synchronization before MRR

2026-12-16, FDL, PMU0, r194, base e50af81 plus diagnostic.patch,
docsClean 400b2ff. Diagnostic 3 reached both ranks and intentionally
stopped at bit 3 (SPL -110). No RdDQS eye scan. See 134 for tag format.

Used the 18-slot RDC template at slots 0–17, CAS S2 = 00d0 in slot 9,
MRR S0 and S1 = 0003 in slot 10, retaining S3 = 7f00/7f10.
The independent RDC control at 200–217 retained CAS S2 = 0000.

All 7168 bytes were present. Each bank gave 384 MRR lane pointers
63→28 and 64 RDC pointers 28→20. Freeze preserved every pointer.
Applying AN25 yields positions 20–27 with nominal sample 24.
R0 primary MR5 was ff throughout. MR8 was 00 except ff at position
20 on D0/D2. Both MR33 and MR34 gave 00 at 24 after either write.
R1 secondary gave 4b/ab/3e/e1 at 24 for every command.

Across the full grid, primary MR5 and MR8 differed at 282/512 locations.
The 32 MR33 differences were 19→00 at positions 14–21 on D0/D2
for both ranks. MR34 never differed. Secondary was invariant even for RDC.
Primary D0/D2 showed 19 at positions 29–35 during MR8 and 14–21
during the following MR33. Repeat and reorder ID reads to test for
stale data before interpreting any of these bytes as an ID.
