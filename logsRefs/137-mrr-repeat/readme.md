<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 137 — Repeat MR33 and MR34 after each pattern write

2026-12-16, FDL, PMU0, r196, base 91410b1 plus diagnostic.patch.
The patch includes the r195 ID control. Both ranks completed before
the intentional bit 3 stop (SPL -110). No eye training ran.

After the six ID reads from 136, each pattern write is followed by
MR33 twice and MR34 twice. Phases 1 and 2 identify first reads after
00 and ff, respectively. Decimal phases 10 and 11 identify repeats.
The final RDC follows Pattern 4 restoration, so it cannot test polarity.

All 15360 bytes were present. Both banks repeated 63→28 on MRR
(896 lane observations each) and 28→20 on RDC (64 each).
Freeze preserved all pointers. Secondary data remained invariant.

Primary first MR33 after writing zero contained 32 ff bytes at 14–21
on R0 D0/D2 and R1 D2, and 10–17 on R1 D0. They disappeared on
repeat, consistent with residual MR5 data. All four repeated reads
were zero at all 512 primary locations each, regardless of polarity.

Position 32 tracked the last five ID reads (19 ff ff 19 ff) except
R1 D0 on the last MR5 (00 at 32, ff at 34–41). No single absolute
position tracked all five on both D0/D2 across both ranks this boot.

AN1 describes MR33/34 as write-only while AN23 recommends MRR.
Do not infer rejected writes from these zeros. Compare RDC FIFO data
directly after each polarity with identical capture reset and PG settings.
