<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 073 — Comparator inversion within constant MRW blocks

2026-12-14, r125, PMU0, cold FDL, FT232. Base 072 plus flip.patch.
Per rank, request MR33/34 = 00, ff, 00 with MR31/32 zero. Each block
uses PG 0000 twice then ffff twice without another MRW. Tags 354/355
include expected PG. Tags 356/357 report shot and 20072/73/7e/7a.

All 24 shots took 28 polls with zero PG mismatches and gates 3/3/0/0.
All 768 main lane samples summed to 2048. Pairing shots 0/2 and 1/3
within blocks, b7 before plus b7 after minus 2048 was +12 or -6 on
dbytes 0,2,3. Dbyte 1 gave zero residual except R0 shot 0 paired
with 2 (+313 on all eight lanes). Its b7 was 0 with PG zero after
the first shot and 2048 with PG ffff. The comparator responds to PG
but the requested DRAM pattern changes did not produce the expected
reversal. Stage 3 diagnostic exit ff, SPL -110. No PMU1 or memory test.
