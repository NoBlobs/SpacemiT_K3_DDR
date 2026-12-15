<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 087 — AN6 RxEn per channel and rank

2026-12-15, r139, PMU0, cold FDL, FT232. Base 086 plus an6.patch.
docsClean fece174. Tag 3d0 reports unit, required dbytes and
20072/73/7e/7a. All gates matched AN6 in A0/B0/A1/B1 order.
The diagnostic keeps the selected channel through phases 1–3.
Only selected dbytes in tags 380/381 are committed.

| Channel (both ranks) | Phase 2 entry | Passes | Commit |
|---|---|---|---|
| A (D0/D1) | 1002/0400 | 18 | 0421/04e1 |
| B (D2/D3) | 0c3e/1002 | 15 | 045f/0421 |

Both channels were enabled again for RDC. All 768 main-lane pairs
matched 086. Stage 3 diagnostic exit ff, SPL -110. No PMU1 or memory test.
