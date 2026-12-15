<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 059 — 6400 MT/s RDC packing, 417841d

2026-12-14, r109. Base 058 plus packed.patch. Intended grid per rank:
outer 32..92 step 4, inner linear offsets 26..49 step 1. Bit 7 is
reserved in the 1D delay word. No change to the 2D encoder.

USB stage and continue acknowledged. FT232 A50285BI by ID resolved to
ttyUSB0. No SPL banner or PMU data within 65 seconds. The download
device remained visible. Execution unconfirmed. No training conclusions.
Retry the same image after a fresh FDL power cycle.

## r110 — Same SPL after a fresh FDL cycle

SPL, IMEM and DMEM hashes verified. USB stage and continue acknowledged.
The FT232 A50285BI resolved to ttyUSB0 at 115200. The serial file
contains only the logger timeout at 65 seconds. No decoded mailbox
records. Even the FDL download messages present in r108 were missing.
The logger only saves complete lines. Execution remains unconfirmed.
Verify the console path before another transfer.

## r111 — UART restored, same image

2026-12-14, FDL, FT232 A50285BI, PMU0, 6400 MT/s, 0x100f.
SPL, IMEM and DMEM hashes verified against r109. WrLvl locked on
shot 5 for all units. RxEn f/f after 18 passes per rank. Linear starts
009f/00a0/009f/00a0 on both ranks, packed ranges 0139–0150 on
dbytes 0/2 and 013a–0151 on 1/3. Outer 4e and 4f moved together.

Each rank completed 384 shots at 28 polls with 27,648 matching inner
readbacks and zero passes. Reception and error masks both 01ff at
every point on all dbytes. Both ranks showed b7 extrema 469–599 and
b8 extrema 425–555. The diagnostic stopped deliberately after rank 1,
stage 3 status 1, SPL -110. No PMU1 validation or memory test.
