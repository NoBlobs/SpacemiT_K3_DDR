<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 076 — AN3 PG broadcast, MRW register checks and counter clear

2026-12-14, r128, PMU0, cold FDL, FT232. Base 075 plus an3.patch.
docsClean c39a1bf. Disable 07f065, write 070f24
through 070f2b, restore 07f065 = 01ff then 07f060 = 0085.
All 72 words verified on 24 launches. Gate readbacks 3/3/0/0.
Tags 35c/35d after six MRW blocks report shot, start/stop/mode
0/19/0, 20041/42/44 zero, 2003d/3e/3f = 1004/1004/0414.

Tags 358/359 before bb, 35a/35b after bb and 352/353 after RDC
encode shot/dbyte and lane pairs as in 075. Of 768 data-lane pairs,
704 had total 2048 before clear, 64 already zero. All 768 were zero
after clear and before launch. All post-launch pairs summed to 2048
and matched 075 exactly. No evidence of stale counters. Per AN3,
dbyte 1 suggests missing capture after the first shot, while 0,2,3
suggest ineffective MRW. No DRAM acknowledgement. Stage 3 diagnostic
exit ff, SPL -110. No PMU1 or memory test.
