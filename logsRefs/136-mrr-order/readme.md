<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 136 — Distinguish current and previous MRR data

2026-12-16, FDL, PMU0, r195, base 91410b1 plus diagnostic.patch.
Same template as 135. Tags follow 134 with phases 4–9 for the six ID
reads. Both ranks completed before the intentional diagnostic stop
at bit 3 (SPL -110). No RdDQS eye scan.

All 11264 bytes were present. Both banks repeated 63→28 on MRR
(640 lane observations each) and 28→20 on RDC (64 each).
Freeze preserved every pointer. Exclude the first MR8 from the
comparison because its predecessor is uncontrolled.

| Primary D0 and D2, both ranks | Second read | Third | Fourth | Fifth | Sixth |
|---|---|---|---|---|---|
| Current MA | 8 | 5 | 5 | 8 | 5 |
| Previous MA | 8 | 8 | 5 | 5 | 8 |
| Positions 0–4, 30–36, 46–47 | 19 | ff | ff | 19 | ff |
| Positions 14–20 | 19 | 19 | ff | ff | 19 |
| Nominal position 24 | 00 | 00 | 00 | 00 | 00 |

All bytes are hex. Primary D1/D3 returned zero on reads 2–6.
Secondary was invariant across all commands. The first MR33 after
writing zero contained 32 ff bytes in primary, consistent with the
preceding MR5. In 135 these were 19 after MR8. All remaining primary
MR33/34 bytes were zero, including after writing ff. This isolates
history dependence but does not validate the rank mapping or MRWs.
Next repeat MR33 and MR34 separately after each write and compare
positions 16, 24 and 32 against the repeated ID control.
