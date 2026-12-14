<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 055 — RDC inner sweep at fixed outer delays

2026-12-14, r105, cold FDL, PMU0, FT232, 6400 MT/s, 0x100f.
Base 054 plus inner.patch. WrLvl locked on shot 5 for every unit.
RxEn f/f in 18 passes per rank. Tags 378/379 show lane 0 of each
dbyte with both inner words 0110, 4e/4f at 0035 and b5 at 1401.

Broadcast 0100..017f to 10/12 on R0 and 11/13 on R1, preserving the
upper bits from lane 0. Commit each pair via 020028/02f0a5/02f077.
Restore per-lane words after each sweep. This tests a low-seven-bit
encoding hypothesis and does not verify effective delay by readback.

Tags 372/373: 128 points per rank, 28 polls each. All four dbytes
reported received 01ff and failure 01ff at every point. Dbyte 0 lane 0
b7 ranged from 511 to 513 on each rank. No passing lane at this outer
setting. This does not exclude a window at other combinations.
Diagnostic exit ff, SPL -110. No PMU1 validation or memory test.
