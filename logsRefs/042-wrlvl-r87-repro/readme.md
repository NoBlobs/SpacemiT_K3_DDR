<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 042 — WrLvl baseline repeat (r91, 2026-12-12)

Rebuilt the source of 76a7bf7 in isolation with the existing patched
U-Boot tree (8756eca9d5a plus local changes), k3_free_wrlvl_probe.config,
SequenceCtrl 0x100f. Staged only the SPL via FDL and captured FT232.
Standalone and SPL IMEM/DMEM matched byte for byte. Compared with
040/r87, DMEM matches but IMEM and SPL hashes differ. This repeats
the observed behavior without establishing binary identity.

PMU0 tags 0x3a0–0x3a3 show Part A ending at 0x503f on both active
dbytes of ChA R0, ChB R0 and ChB R1. ChA R1 ends at 0x2000 and
0x1c18 (r87 had 0x2000 and 0x1c1a). All Part B lock masks are zero
despite stage 1 reporting success. RxEn reports mask 0xf on both ranks.
The RdDQS comparator probe deliberately returns failure after the sweep
(243 polls at the last tap). Stage 3 reports 1, PMU0 sends 0xff, then
SPL reports -110. No full training or memory test.

Next isolate individual WrLvl changes against this baseline.
