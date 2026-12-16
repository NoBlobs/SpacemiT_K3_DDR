<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 139 — Paired RDC bursts with and without a reset pulse

2026-12-16, FDL, PMU0, r198, base 91410b1 plus diagnostic.patch.
Both ranks completed before the intentional bit 3 stop (SPL -110).
No eye scan. Same ID control, pattern order and tags as 138.

Even tags 12, 14, 16 and 18 pulse 2f0a0 before RDC. Odd tags repeat
the same burst with the 32 DFI clock wait but no pulse. Both clear
1f00a before launch and restore it afterwards. CAS S2 remains 0000.

All 14336 bytes were present. Both banks showed 63→28 with the pulse
and 28→20 without it (256 RDC lane observations per condition per
bank). Freeze preserved every pointer. Primary position 32 tracked
the last five ID reads on D0/D2 of both ranks (19 ff ff 19 ff).

All 3072 primary bytes for 00, ff and 00 were zero. Pattern 4 returned
zero with reset. Without reset only D1 position 7 returned aa on both
ranks (2 of 512 bytes). Secondary was invariant across all RDC bursts.
The fixed launch order confounds any small difference with burst history.
Omitting the pulse alone did not recover the polarity response.

Next hold the pulse sequence and CAS constant and compare 1f00a low
versus high during RDC. Keep the same ID control.
