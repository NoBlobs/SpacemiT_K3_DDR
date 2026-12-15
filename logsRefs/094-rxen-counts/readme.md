<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 094 — Phase 1 lane 0 counts

2026-12-15, r146, PMU0, cold FDL, FT232. Base 093 plus counts.patch.
Restore aa seed 0800. Seven-word 3e2 records give unit, snapshot
(0 after 97 bursts, 1 after the fine step and one more burst), and
four packed b7/b8 pairs. No intervening clear. Decimal counts:

| Rank | Snapshot | D0 | D1 | D2 | D3 |
|---|---|---|---|---|---|
| 0 | 0 | 776/0 | 0/776 | 768/8 | 776/0 |
| 0 | 1 | 784/0 | 8/776 | 768/16 | 784/0 |
| 1 | 0 | 768/8 | 0/776 | 768/8 | 776/0 |
| 1 | 1 | 768/16 | 8/776 | 768/16 | 784/0 |

A/B took 18/15 passes. R1 D0 committed 045d versus 0421 in 092.
All 768 main-lane RDC pairs matched 092. The constant PG result
does not establish valid reception. Diagnostic exit ff, SPL -110.
No PMU1 or memory test.
