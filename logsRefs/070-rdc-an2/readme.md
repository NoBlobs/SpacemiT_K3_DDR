<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 070 — AN2 rank-specific MRW and full per-edge delay grid

2026-12-14, r122, PMU0, cold FDL, FT232. Base 069 plus an2.patch.
The proposed PG rotation was superseded before staging. docsClean
4a10326 specifies five MRWs per rank in slots 0–19, no MR46, and
one pulse per Vref row. Tests check all descriptor words for both ranks.

Rows 0–3 use 2801 and 4e = 50/58/66/74 decimal, rows 4–7 use 1401
and 4f = 46/54/62/70. Diagnostic scans each edge independently.
Tags 350/351 report row, Vref, mask, completed taps, monitored CSR
mismatches, incomplete counts and final polls. Tags 352/353 report
(row << 16) | dbyte, then (minimum b7 << 16) | first offset for
each lane. Each row covers all linear offsets 0–127.

All 2048 launches completed, zero monitored mismatches and zero
incomplete counts across 73728 lane samples. For lanes 0–7 the row
minima ranged 510–728 rising and 469–554 falling on each rank.
No passing tap. MRW SRAM verification does not confirm DRAM reception.
Stage 3 diagnostic exit ff, SPL -110. No PMU1 or memory test.
