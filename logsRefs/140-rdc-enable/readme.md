<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 140 — AN26 RDC capture enable

2026-12-16, FDL, PMU0, r199, base d02d72d plus diagnostic.patch,
docsClean 7d6ad38. Diagnostic 3 completed both ranks before the
intentional bit 3 stop (SPL -110). No eye scan ran.

Same tags, patterns and reset pairs as 139. Hold 1f00a high for RDC
and low for MRR. Native tests check both values at launch. The normal
RdDQS path already sets 1f00a high.

All 14336 bytes were present. Both banks repeated 63→28 with reset
and 28→20 without. Primary position 32 on the last five ID reads
gave 19 ff ff 19 ff on D0/D2 and all zeros on D1/D3 for both ranks,
consistent with AN26. Secondary data was invariant across RDC bursts.

All 4096 primary RDC bytes matched r198 by rank, dbyte, tag and position.
Only the second Pattern 4 launch returned aa at D1 position 7 on each
rank. No 00/ff polarity response. The enable change alone did not
restore RDC. AN26 supersedes AN23 on write-only MR33/34. Next read
MR16 and MR20, then verify a reversible RW change and restoration
before drawing conclusions about high-speed MRW acceptance.
