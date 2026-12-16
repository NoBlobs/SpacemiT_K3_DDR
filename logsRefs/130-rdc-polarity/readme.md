<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 130 — Constant-pattern polarity after AN22

2026-12-16, cold FDL, FT232, PMU0, r189, 0x100f, RDC_DIAGNOSTIC=1.
DevInit, LPCA, WrLvl and RxEn passed. The diagnostic stops intentionally
after both ranks (stage 3 status 1, mailbox ff, SPL -110).

Tags 352/353 contain 768 main-lane b7/b8 pairs. All sum to 1024 and
all match experiment 122/r177 exactly. With PG zero, b7 is 771/0/771/771
except R0 D1 on the first rising sample (222). With PG ffff it is
253/1024/253/253. All eight lanes agree within each dbyte. The MR33/34
00 block and subsequent ff block match in all 256 paired observations.
The comparator responds to the PG but shows no reproducible response
to DRAM pattern changes. This does not establish whether the MRWs
reached DRAM or the receive path is sampling the wrong data.
