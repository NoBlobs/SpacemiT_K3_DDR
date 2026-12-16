<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 129 — FSP read-mode inputs and readback

2026-12-16, cold FDL, FT232, PMU0, 0x100f. Base 51a6f0c plus r188.patch.
After POST_SWITCH, tag 4a7 reported MR1=b0, MR10=58, MR20=02 from the
message block, calculated 020015=0 and read back 0. Tag 4a0 again read
0 before the first RDC. These are firmware inputs, not DRAM MRR results.
The AN17 formula gives zero for these inputs. AN22 remains open.

DevInit, LPCA, WrLvl and RxEn passed. R0 rising minima on each of four
Vref rows were 510/512/510/510 with no invalid counts. No window.
PMU0 reported failure at stage 3 and SPL returned -110.
