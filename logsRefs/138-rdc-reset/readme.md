<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 138 — Direct RDC polarity with independent FIFO resets

2026-12-16, FDL, PMU0, r197, base 91410b1 plus diagnostic.patch.
Both ranks completed before the intentional bit 3 stop (SPL -110).
No eye scan. The patch records the build before two additional native
assertions checking the final rank flag and restored pattern.

After the ID control from 136, write 00, ff, 00 and Pattern 4.
Run two RDC bursts at slots 200–217 immediately after each write.
Decimal tags 12–19 follow launch order, MA zero. Reset before every
burst using the MRR procedure, including 1f00a gating. CAS S2 remains
0000 for RDC and 00d0 for MRR. No MR33/34 readback is assumed.

All 14336 bytes were present. Both banks gave 63→28 for every command
(896 lane observations per bank), unchanged after freeze. Primary D0/D2
at position 32 tracked the last five ID reads on both ranks (19 ff ff
19 ff). All 4096 primary RDC bytes were zero. Secondary data was
invariant across all eight RDC launches at each location.

In 137 the final Pattern 4 RDC started at 28 and ended at 20 without
the reset sequence. The different history and gating prevent attributing
the change to reset alone. Compare paired RDC launches with and without
the reset pulse, holding 1f00a, CAS, PG and the pattern constant.
