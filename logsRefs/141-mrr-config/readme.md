<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 141 — MR16 and MR20 before and after RDC

2026-12-16, FDL, PMU0, r200, base d02d72d plus diagnostic.patch,
docsClean 7d6ad38. Both ranks completed before the intentional bit 3
stop (SPL -110). No eye scan. The patch includes r199. The host test
was subsequently extended to check Pattern 4 before MRR overwrites SRAM.

As in 140, with decimal tags 20–23 after the ID control and 24–27
after Pattern 4. Each group reads MR16 twice then MR20 twice.
All 22528 bytes were present. Primary position 32, hexadecimal:

| Rank / dbyte | MR16 before | MR20 before | MR16 after | MR20 after |
|---|---|---|---|---|
| R0 D0 | 45 45 | c4 44 | 00 45 | 44 44 |
| R0 D2 | 45 45 | 00 00 | 00 45 | 00 00 |
| R1 D0 | 45 45 | 00 00 | 00 45 | 00 00 |
| R1 D2 | 45 45 | 00 00 | 00 45 | 00 00 |

All four lower bytes tracked 19 ff ff 19 ff on the last five ID reads.
No MR20 read yielded the programmed 02 in primary positions 0–4,
30–36 or 46–47. The first post-RDC MR16 differs from its repeat.
Do not infer MRW rejection from these captures alone. All 4096 primary
RDC bytes matched 140. Next interleave MR8, MR16 and MR20 with repeated
reads to check history and whether MR20 behaves like a readable register.
