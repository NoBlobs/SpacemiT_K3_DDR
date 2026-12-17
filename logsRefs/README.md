<!-- SPDX-License-Identifier: GPL-2.0-or-later -->
# logsRefs — experiment reference logs

One directory per experiment whose result matters for the documentation,
numbered in order: `000-<name>`, `001-<name>`, …

Each directory contains:

- `readme.md` — filled from [TEMPLATE.md](TEMPLATE.md);
- `serial.log` — raw console capture with host timestamps (`tools/serial_log.py`);
- `mbox.txt` — decoded mailbox stream (`tools/mbox_decode.py`);
- `FSBL.sha256`, firmware `*.sha256`, `uboot.rev`, `.config` used.

Pages in `docs/` cite these as `logsRefs/NNN-<name>/readme.md`. Negative results
that close a hypothesis are recorded too. Runs without a relevant finding stay
in `build/bench/` (not versioned).

| # | Experiment | Status | Main finding |
|---|---|---|---|
| 000 | [probe-first-boot-mailbox](000-probe-first-boot-mailbox/readme.md) | done | PMU starts at `0x1fc` via vector table; PMU-side mailbox polarity is inverse of docsClean BR-09 |
| 001 | [probe-core-mailbox-rtc](001-probe-core-mailbox-rtc/readme.md) | done | Mailbox fix confirmed; BCRs (RF16, barrel shifter, div, mpy, 64 KiB CCMs); RTC ≈ 400 MHz; IMEM data-readable |
| 002 | [csr-readout-pmu-vs-host](002-csr-readout-pmu-vs-host/readme.md) | done | PMU reads all 5170 phypara CSRs + ACSM identically to the host; pre-training baseline; ACSM is random before training |
| 003 | [devinit-clock-period-counters](003-devinit-clock-period-counters/readme.md) | done (negative) | docsClean/07 calibration alone: period counters stay 0; `0x20011` starts at `0x6f`; PLL lock status 0 |
| 004 | [csr-range-scan](004-csr-range-scan/readme.md) | done | 1792 CSRs of groups 0x02/0x04/0x0c read safely; host-table values confirmed; 46 reset/status values; ACSM control range all 0 |
| 005 | [pll-public-registers](005-pll-public-registers/readme.md) | done (negative) | DDR4-PHY PLL registers 0x200c5/c7/ca/cc do not exist on the K3; writes to unimplemented CSRs are ignored |
| 006 | [devinit-phases-1-4](006-devinit-phases-1-4/readme.md) | done (partial) | Phases 1–4 run as specified; counters enable but read a constant 0x240; 0x1f0xx broadcasts to all ranks |
| 007 | [devinit-0041e77](007-devinit-0041e77/readme.md) | done (partial) | DevInit per 0041e77; bit 10 falling edge latches; counters saturate once 0x200a2 bit 1 is set in step 3.5 (0x200a2=1 gives 0x250); buckets 0x7353/0x0073 match; ACSM busy stuck at 1 |
| 008 | [devinit-991bb0f](008-devinit-991bb0f/readme.md) | done (partial) | Phase 0 + 0x800004cc descriptors + documented delays: PHY PLL runs, T_ca = 0x84–0x86 (reference); 0x100d5 → 0x43 in step 3.6; ACSM still busy, MRW burst not sent |
| 009 | [devinit-19ab858](009-devinit-19ab858/readme.md) | done | DevInit per 19ab858 completes (status OK) on both PHYs; ACSM_DONE polarity confirmed; MRW burst executed; step 3.6 lanes 1–8 fall back to 5 |
| 010 | [devinit-8aa6257](010-devinit-8aa6257/readme.md) | done | Step 3.6 per rank selects k = 2 on all ranks (reference); ZQ MPC burst executed; `0xc0086` reads 1, not 3 |
| 011 | [refenv-host-restore](011-refenv-host-restore/readme.md) | done | Free DevInit + host restore of the docsClean reference envelope: DDRC up, memory test clean in 1 of 2 boots (other: +0x100 offset errors) |
| 012 | [refenv-fdl-e1-restore](012-refenv-fdl-e1-restore/readme.md) | done | All nine FDL envelopes (E1–K3) + docsClean/11 restore rules: memory test clean in 3 of 10 boots; failures are per byte lane (bits 8–15 a burst off, bits 16–23 `0xff`), with identical DevInit outputs |
| 013 | [host-assisted-quickboot](013-host-assisted-quickboot/readme.md) | done | Saved phypara before DRAM reset/MRW, free quickboot path with DLL recalibration, Pass 3 after: 16 GiB memory test clean in 3 of 3 boots once the rank-1 write-leveling `0x01r00d` (missing from the docsClean lists) is restored; later boots: 5 of 7 overall (see 015) |
| 014 | [uboot-on-free-quickboot](014-uboot-on-free-quickboot/readme.md) | done | U-Boot relocates and runs on DRAM brought up by the free quickboot path; 52 MB loaded and CRC-checked; Linux not started (no OpenSBI in the USB/FDL chain) |
| 015 | [host-read-eye-scan](015-host-read-eye-scan/readme.md) | done | Host scan of `0x01<r><l>4e/4f`: per-bit read windows ~100 taps wide, trained values near the centre, margin ≥ 24 taps; `0x200cf` stuck at `0x1f`; quickboot path clean in 5 of 7 boots |
| 016 | [quickboot-8110257](016-quickboot-8110257/readme.md) | done | DLL recalibration samples the reference code (`0x0c`/`0x0d`) with the 8110257 order; byte-lane failures remain. First RdDQS probe from our firmware: the entry-200 burst runs, but `0x01<d><l>b7` stays `0` at every delay (compare not armed). Host cannot rewrite the message block after a PMU run |
| 017 | [rddqs-compare-armed](017-rddqs-compare-armed/readme.md) | done (negative) | RdDQS probe with the eae6813 arming (pattern generator, pattern MRs, `MR46`, `0x01f001`): `0x01<d><l>b7` stays `0` even with write delays swept over 0..504; `0x000a4`, `0x200f8` and the reference clock do not change it |
| 018 | [quickboot-fsp-switch](018-quickboot-fsp-switch/readme.md) | done | Quickboot with the two-pass MR sequence and FSP switch of docsClean eae6813: 2 of 3 boots clean; the coarse per-boot misalignment remains |
| 019 | [e00a07a-probe-and-quickboot](019-e00a07a-probe-and-quickboot/readme.md) | done | Quickboot with the switch back to the direct clock before the DLL recalibration (docsClean e00a07a): 16 GiB memory test clean in 10 of 10 boots. RdDQS probe with the corrected preconditions, firmware-built burst and ACSM routing: `0x01<d><l>b7` still `0`; the probe leaves the memory failing |
| 020 | [acsm-sram-write-gate](020-acsm-sram-write-gate/readme.md) | done | PMU writes to ACSM SRAM (`0x90082000+`) require `0x20041=0`, `0x2002a=0`, and `0x20037[6]=1` (restored before `acsm_run_oneshot`); `DevInit`, `LPCA`, `WrLvl`, and `RxEn` all pass (`status=0`) on both PMUs |
| 021 | [comparator-0xbc-and-devinit-acsm-gate](021-comparator-0xbc-and-devinit-acsm-gate/readme.md) | done | Fixed DevInit `acsm_reset_ptr()` SRAM gate and `0x70000 | (l << 8)` stride; proved `0x01<d>0bc` tracks `b9`/`ba` (`0x01ff` vs `0`) rather than delay eye; queued `0x70065=0x01ff` + full `0x100xx`/`0x700xx` diff probe (`r32`) |
| 022 | [no-dram-feedback-any-stage](022-no-dram-feedback-any-stage/readme.md) | done (negative) | `0x01<d>0bc = 0x1ff` for both an all-0 and an all-1 pattern: the compare is pattern-independent. WrLvl (`found=0`) and RxEn (no window) also never saw the DRAM respond; their `status=0` is the pre-training fallback, not a pass |
| 023 | [rddqs-2cff13d-contract-probe](023-rddqs-2cff13d-contract-probe/readme.md) | done (negative) | RdDQS after quickboot with the docsClean 2cff13d arming (`b5 = (vref<<10)\|1`, 5-write `bb` clear, `b9 = ba = 0`, `0x01f001 = 0`, `MR46 = 0`, no `MR31`–`MR34`): `0x01<d><l>b7` stays `0` for `0x4e` = 0..126 on all lanes; the 2D eye is flat |
| 024 | [csr-diff-good-vs-bad-read](024-csr-diff-good-vs-bad-read/readme.md) | done (negative) | After quickboot, one entry-200 burst with `0x4e/4f` trained vs. `0` vs. `126`: of 5632 CSRs (group `0x01` dbyte 0, `0x07`, `0x02`), only the pattern generator `0x70061..64` changes, and it changes on every burst; nothing depends on the read delay |
| 025 | [planb-devinit-only-baseline](025-planb-devinit-only-baseline/readme.md) | done | Plan B baseline (`SequenceCtrl = 0x1001`, override fixed in the SPL): DDRC up, CPU reads return data with a 64-byte period and unstable re-reads, writes do not land; the SPL then hangs on a read |
| 026 | [quickboot-regression-1419ecd](026-quickboot-regression-1419ecd/readme.md) | done | Commit 1419ecd made `quickboot_run()` restore phypara from empty DMEM, overwriting the SPL restore (SPL hang in DDRC activation); with that code behind `QB_STANDALONE` the reference quickboot is clean again (memtest 0 errors) |
| 027 | [mainline-free-quickboot](027-mainline-free-quickboot/readme.md) | done | Mainline U-Boot (v2027.01-rc3) + community K3 SPL/DDR patches + our port (free firmware IMEM/DMEM, E1 envelope, host-assisted quickboot): bootrom accepts the image over FDL, memtest 0 errors in 16 GiB (1 boot) |
| 029 | [uboot-ddr-fw-build](029-uboot-ddr-fw-build/readme.md) | done | `patches-ddr`: mainline U-Boot builds the free PMU firmware from `src/` (symlink `pmu-fw`) or takes external IMEM/DMEM blobs; same bytes as the project build; quickboot + memtest 0 errors (r50) |
| 034 | [quickboot-from-spi](034-quickboot-from-spi/readme.md) | done | SPL reads the `DDRT` envelope from the SPI NOR at `bootinfo + 0x10000` (CRC checked, read only) and quickboots with the free firmware: memtest 0 errors in 16 GiB, chain to U-Boot proper (r74, envelope saved there by the SpacemiT software); `E1` written by hand from U-Boot proper (r75) and quickboot from it, memtest 0 errors (r76) |
| 035 | [planb-baseline-mainline](035-planb-baseline-mainline/readme.md) | done | Plan B baseline on mainline: `SequenceCtrl` override only lands when the whole message block is rewritten in increasing order (`docsClean/06`; r77/r78 dropped, r79 ok); DevInit + LPCA only, DDRC up, reads DRAM-dependent but unstable with a 64-byte period, writes do not land, bus stalls (as `025`) |
| 036 | [planb-rxen-stability](036-planb-rxen-stability/) | in progress | Plan B RxEn sweep by read stability (r80): reads of unwritten DRAM nearly stable at every `0x01f020` value, bus stall at `0xe80`; CSR read-back invalid (needs `0xd0000 = 0`) |
| 037 | [comparator-live-d9daa53](037-comparator-live-d9daa53/readme.md) | done | Plan A: with the docsClean `d9daa53` contract (`b9 = ba = 1`, routing on) the PHY compare responds for the first time: `0bc = 0x1ff` (data captured), `b7`/`b8` read counts summing to 180, all lanes fail at every RdDQS tap (RxEn not trained yet) (r81) |
| 038 | [rxen-mode0-c2f4224](038-rxen-mode0-c2f4224/readme.md) | in progress | Plan A: RxEn mode 0 runs with status 0; with the substitute burst (r82) `b7` is 0 from the first pass; with the documented bursts of `e56f1e7` (r83) dbytes 0/2/3 never match a beat in 40 coarse steps (`b7 != 0`, `b8 = 0`), gate not found; WrLvl was skipped (`0x100d`) |
| 039 | [wrlvl-standin-2574eaf](039-wrlvl-standin-2574eaf/readme.md) | blocked | Plan A: WrLvl to the `2574eaf` contract with stand-in Part A/B bursts (`0x100f`, r84): Part A does not move `aa` (`0x2000`), Part B sees `b7 == 0` everywhere, commit `0x0580`; RxEn then locks spuriously at pass 0; needs the Part A/B halfwords (AH1) |
| 040 | [wrlvl-rxen-2137261](040-wrlvl-rxen-2137261/readme.md) | in progress | Plan A: WrLvl + RxEn (`0x100f`). r85: RxEn trains dbyte 0 as the docsClean trace (`0x045d`). r87 with `2505e39` (feedback routing, Part B arming, broadcast restore): **RxEn trains all 4 dbytes** (6 of 8 values in the `E1` range); WrLvl Part A still runs away on 3 of 4 channel/rank units, Part B `b7 = 0x10` constant, RdDQS one-shot still 243 polls |
| 041 | [wrlvl-parta-state](041-wrlvl-parta-state/readme.md) | done | WrLvl Part A runs away on every unit with the `6c727d2` sequence; `0x02003d/3e = 0x0402` and `0x01ffbf = 0` before Part A (r89), nor the other rank's `MR18 = 0x80` / target `0x4d` / no gating (r90) change it; waiting for AK1 |
| 042 | [wrlvl-r87-repro](042-wrlvl-r87-repro/readme.md) | done | r91 repeats ChA R1 partial adjustment with 76a7bf7. No Part B lock. |
| 043 | [wrlvl-rdc-b8c0866](043-wrlvl-rdc-b8c0866/readme.md) | done | r93 differentiated on B0, A1 and B1. No B lock. Clearing 210 reduced polls from 188 to 18 without reception. |
| 044 | [wrlvl-state](044-wrlvl-state/readme.md) | done | r94 only A0 retained 0108/2 at sync and Part A. All units showed 1014 in 3f. |
| 045 | [wrlvl-first-sync](045-wrlvl-first-sync/readme.md) | done | r95 clearing 020042/44 recovered differentiated A0 feedback. No Part B lock. |
| 046 | [wrlvl-bit3](046-wrlvl-bit3/readme.md) | done | r96 verified 101c, no Part B lock. RxEn R0 mask e despite status zero. |
| 047 | [rxen-control](047-rxen-control/readme.md) | done | r97 repeated r95 PMU images. RxEn f/f, no Part B lock. |
| 048 | [rxen-status](048-rxen-status/readme.md) | done | r98 RxEn f/f, status zero. No Part B lock. |
| 049 | [rdc-rank1](049-rdc-rank1/readme.md) | done | r99 R1 short RDC 188 to 18 polls after clearing slot 210. No reception. |
| 050 | [wrlvl-comparator](050-wrlvl-comparator/readme.md) | done | r100 active b5=1, b7 rises to 10 and never falls. |
| 051 | [wrlvl-delay](051-wrlvl-delay/readme.md) | done | r101 all 88 requested delays read back correctly, no Part B lock. |
| 052 | [wrlvl-last-step](052-wrlvl-last-step/readme.md) | done | r102 no extra increment. RxEn increased by 0x80 on dbytes 0,1,3. No Part B lock. |
| 053 | [wrlvl-lock](053-wrlvl-lock/readme.md) | done | r103 PMU0 all four units locked on shot 5. RxEn f/f. No R0 RDC window. |
| 054 | [rdc-both-ranks](054-rdc-both-ranks/readme.md) | done | r104 WrLvl lock repeated. Both ranks received 1ff and failed 1ff across 64 taps. |
| 055 | [rdc-inner](055-rdc-inner/readme.md) | done | r105 both ranks failed every inner candidate at fixed 4e/4f. |
| 056 | [rdc-grid](056-rdc-grid/readme.md) | done | r106 all 36864 inner reads matched. No passing lane across 512 rank/point pairs. |
| 057 | [rdc-al1](057-rdc-al1/readme.md) | done | r107 Pattern 4, packed delays, no pass. d5 and PG readbacks differ from AL1. |
| 058 | [rdc-readbacks](058-rdc-readbacks/readme.md) | done | r108 PG 62/64 read 007f immediately. RDC d5 unchanged by pulse. |
| 059 | [rdc-packed](059-rdc-packed/readme.md) | done | r111 UART restored. All 55296 delay readbacks matched. No passing lanes on either rank. |
| 060 | [rdc-edges](060-rdc-edges/readme.md) | done | r112 separate edge sweeps, no passing lane. R1 counter extrema identical across edges. |
| 061 | [rdc-invert](061-rdc-invert/readme.md) | done | r113 lane 0 PG inversion reversibly exchanged b7/b8 ranges on dbytes 0, 2, 3. |
| 062 | [rdc-constants](062-rdc-constants/readme.md) | done | r114 lane 0 constant tests suggest all zeros on dbyte 1, roughly 75% ones elsewhere. |
| 063 | [rdc-mr-invert](063-rdc-mr-invert/readme.md) | done | r115 dbyte 1 b7 fell to 256 and stayed there after the restore request. |
| 064 | [rdc-mr-control](064-rdc-mr-control/readme.md) | done | r116 repeated 36/a5 did not reproduce the dbyte 1 drop. |
| 065 | [rdc-mr-early](065-rdc-mr-early/readme.md) | done | r117 dbyte 1 transition moved to shot 8 with c9/5a and persisted. |
| 066 | [rdc-edge-masks](066-rdc-edge-masks/readme.md) | done | r118 b7+b8 = 2048 with both edges, 1024 with either mask. |
| 067 | [rdc-repeat](067-rdc-repeat/readme.md) | done | r119 measured 1024 per edge at repeat 0f and 512 at 07. |
| 068 | [rdc-edge-delay](068-rdc-edge-delay/readme.md) | done | r120 per-edge delay sweep at fixed Vref, b7 = 469–777 of 1024. |
| 069 | [rdc-edge-vref](069-rdc-edge-vref/readme.md) | done | r121 four Vrefs per edge and 16 delay offsets, no pass. |
| 070 | [rdc-an2](070-rdc-an2/readme.md) | done | r122 rank-specific AN2, 2048 launches, no passing tap. |
| 071 | [rdc-constant](071-rdc-constant/readme.md) | done | r123 invalid control, 64 of 72 PG words read nonzero on every shot. |
| 072 | [rdc-direct](072-rdc-direct/readme.md) | done | r124 all PG words zero, no data lane followed the requested MR changes. |
| 073 | [rdc-pg-flip](073-rdc-pg-flip/readme.md) | done | r125 PG inversion nearly exchanged counters, gates 3/3/0/0 throughout. |
| 074 | [rdc-reverse](074-rdc-reverse/readme.md) | done | r126 reversed constant MRW order, all 768 data-lane pairs identical to r125. |
| 075 | [rdc-preamble](075-rdc-preamble/readme.md) | done | r127 changed RDC preamble, all 768 main-lane pairs unchanged. |
| 076 | [rdc-an3](076-rdc-an3/readme.md) | done | r128 corrected broadcast and confirmed bb clears all data-lane counters before RDC. |
| 077 | [rdc-sram](077-rdc-sram/readme.md) | done | r129 both SRAM ranges matched in all six checks. |
| 078 | [rdc-rxen](078-rdc-rxen/readme.md) | done | r130 RxEn readbacks matched both ranks before and after RDC. |
| 079 | [rdc-gate](079-rdc-gate/readme.md) | done | r131 dbyte 1 RxEn minus 0x40, all main-lane pairs unchanged. |
| 080 | [rdc-tmrw](080-rdc-tmrw/readme.md) | done | r132 AN4 RDC MRW timing, all main-lane pairs matched r130. |
| 081 | [rxen-trace](081-rxen-trace/readme.md) | done | r133 dbyte 1 aa = 001f after 97 bursts, last to lock on both ranks. |
| 082 | [rxen-sync](082-rxen-sync/readme.md) | done | r134 all aa began at 0800, dbyte 1 reached 001f during the 97 bursts. |
| 083 | [rxen-first](083-rxen-first/readme.md) | done | r135 dbytes 1 and 2 both reached 043f after one burst, then diverged. |
| 084 | [rxen-32](084-rxen-32/readme.md) | done | r136 D1 and D2 separated by 62 fine steps after 32 bursts. |
| 085 | [rxen-two](085-rxen-two/readme.md) | done | r137 D1 and D2 differed by two fine steps after two bursts. |
| 086 | [rxen-an5](086-rxen-an5/readme.md) | done | r138 AN5 timing with CS 3, 18 passes on both ranks and unchanged RDC. |
| 087 | [rxen-an6](087-rxen-an6/readme.md) | done | r139 verified A0/B0/A1/B1 gates. A took 18 passes, B took 15. |
| 088 | [rxen-routing](088-rxen-routing/readme.md) | done | r140 uniform detector and routing values across all 16 snapshots. |
| 089 | [rxen-arm](089-rxen-arm/readme.md) | done | r141 b9/ba before phase 1 load, unchanged RxEn and RDC. |
| 090 | [rxen-direct](090-rxen-direct/readme.md) | done | r142 all four direct phase 1 loads verified without fallback. |
| 091 | [rxen-direct-all](091-rxen-direct-all/readme.md) | done | r143 all 16 direct loads verified, unchanged RDC. |
| 092 | [rxen-quiet](092-rxen-quiet/readme.md) | done | r144 deferred logging, unchanged RxEn and RDC. |
| 093 | [rxen-seed](093-rxen-seed/readme.md) | done | r145 seed 0820 increased RxEn spread, unchanged RDC. |
| 094 | [rxen-counts](094-rxen-counts/readme.md) | done | r146 D1 phase 1 counts 0/776 then 8/776 on both ranks. |
| 095 | [rxen-track](095-rxen-track/readme.md) | done | r147 D1 and D2 separated between samples 2 and 8, early R1 D2 lock. |
| 096 | [rxen-lock](096-rxen-lock/readme.md) | done | r148 continuous 97 bursts, phase 2 completed in 14/18/15/14 passes on both ranks. |
| 097 | [rxen-65](097-rxen-65/readme.md) | done | r149 D1 reached 003f after 65 uninterrupted bursts on both ranks. |
| 098 | [rxen-an9](098-rxen-an9/readme.md) | done | r150 closing MRWs completed, receiver registers differ from AN9. |
| 099 | [rx-stage](099-rx-stage/readme.md) | done | r151 DevInit changes a3 and 0f, while 00 and 57 already differ at entry. |

Scope: only DDR PMU firmware work and U-Boot patches for the free DDR
firmware. Other U-Boot board logs (storage, USB boot, SPL layout) are in
`U-Boot/logs/`; numbers 028, 030, 031, 032 and 033 moved there and are not reused.
| 100 | [rxen-a3](100-rxen-a3/readme.md) | done | r152 Entry a3 during RxEn left commits and RDC unchanged. |
| 101 | [rxen-0f](101-rxen-0f/readme.md) | done | r153 Entry 0f during RxEn left commits and RDC unchanged. |
| 102 | [rxen-both](102-rxen-both/readme.md) | done | r154 Entry a3 and 0f together during RxEn matched r151–r153. |
| 103 | [rdc-edges](103-rdc-edges/readme.md) | done | r156 Both edges counted 1024 beats without tracking MR33/34. |
| 104 | [rdc-grid](104-rdc-grid/readme.md) | done | r157 No zero-error sample in 65536 valid Pattern 4 measurements. |
| 105 | [rdc-readback](105-rdc-readback/readme.md) | done | r158 All delay and Vref readbacks matched. No passing lanes. |
| 106 | [rdc-gate](106-rdc-gate/readme.md) | done | r159 No passing point across 13 relative RxEn offsets per rank. |
| 107 | [wrlvl-seed](107-wrlvl-seed/readme.md) | done | r160 WrLvl matched both ranks. RxEn spread 128 steps, no RDC window. |
| 108 | [rxen-active](108-rxen-active/readme.md) | done | r161 Inactive aa stayed at 0800. Active RxEn unchanged, no eye. |
| 109 | [rdc-recheck](109-rdc-recheck/readme.md) | done | r162 No MR33/34 tracking after WrLvl correction. 760/768 pairs matched r156. |
| 110 | [rxen-direction](110-rxen-direction/readme.md) | done | r163 All eight trackers reversed direction with explicit seeds. Continuous RxEn unchanged. |
| 111 | [lpca-an12](111-lpca-an12/readme.md) | done | r165 Four low-speed MR12 launches completed. RDC matched r162. |
| 112 | [rxen-single](112-rxen-single/readme.md) | done | r166 Separate Phase 1 launches. All four units locked in 15 Phase 2 passes. RDC unchanged. |
| 113 | [rxen-settle](113-rxen-settle/readme.md) | done | r167 All eight PMU0 RxEn values in range. RDC unchanged. |
| 114 | [rdc-single](114-rdc-single/readme.md) | done | r168 Splitting RDC launches left all 768 pairs unchanged. |
| 115 | [rdc-trained](115-rdc-trained/readme.md) | done | r169 All RxEn values in range. Pattern 4 minima matched r158. |
| 116 | [rdc-direct](116-rdc-direct/readme.md) | done | r170 Four direct loads verified. No passing Pattern 4 sample. |
| 117 | [rdc-mrw-split](117-rdc-mrw-split/readme.md) | done | r171 Ten separate MRWs completed. No passing Pattern 4 sample. |
| 118 | [cold-an13](118-cold-an13/readme.md) | done | r173 Pre-reset flush failed before the AN13 batches. |
| 119 | [cold-flush](119-cold-flush/readme.md) | done | r174 Both flushes completed. MR28 blocked by 18 SRAM mismatches. |
| 120 | [cold-verified](120-cold-verified/readme.md) | done | r175 All 23 cold launches completed. No passing Pattern 4 sample. |
| 121 | [rdc-channels](121-rdc-channels/readme.md) | done | r176 Per-channel MRW and restore verified. No passing Pattern 4 sample. |
| 122 | [rdc-an13](122-rdc-an13/readme.md) | done | r177 All 768 pairs matched r168 after AN13. |
| 123 | [rdc-b9](123-rdc-b9/readme.md) | done | r179 Verified b9=1 on four dbytes. All 768 pairs matched r177. |
| 124 | [rdc-b9-grid](124-rdc-b9-grid/readme.md) | done | r180 No passing point with b9=1 and PG enable last. |
| 125 | [cold-an16](125-cold-an16/readme.md) | done | r183 All 24 cold launches completed. Pattern 4 minima matched r180. |
| 126 | [cold-an17](126-cold-an17/readme.md) | done | r185 RxEn passed. No R0 rising eye after AN17. |
| 127 | [an20-regression](127-an20-regression/readme.md) | done | r186 reproduced the R0 rising RdDQS failure of r185. |
| 128 | [an21-snapshot](128-an21-snapshot/readme.md) | done | r187 read 020015=0. PG and DQ map matched. |
| 129 | [fsp-inputs](129-fsp-inputs/readme.md) | done | r188 MR1=b0, MR10=58, MR20=02. 020015 calculated and read as zero at both checkpoints. |
| 130 | [rdc-polarity](130-rdc-polarity/readme.md) | done | r189 All 768 pairs match r177. No repeatable DRAM polarity response. |
| 131 | [mrr-fifo](131-mrr-fifo/readme.md) | done | r190 All primary FIFO samples zero, all post-freeze pointers 63. |
| 132 | [mrr-banks](132-mrr-banks/readme.md) | done | r191 Both banks read fc00/0000 before MRR, after done and after freeze. |
| 133 | [an24-capture](133-an24-capture/readme.md) | done | r192 FIFO pointers move. MRR data does not distinguish addresses. |
| 134 | [fifo-grid](134-fifo-grid/readme.md) | done | r193 No MR33/34 polarity response across 64 positions in either bank. |
| 135 | [mrr-wck](135-mrr-wck/readme.md) | done | r194 MRR ends at 28. Primary varies, secondary invariant. No nominal polarity flip. |
| 136 | [mrr-order](136-mrr-order/readme.md) | done | r195 Primary D0/D2 track current MA at 32 and previous MA at 16. |
| 137 | [mrr-repeat](137-mrr-repeat/readme.md) | done | r196 Residual ff disappears on repeat. ID position 32 varies on R1 D0. |
| 138 | [rdc-reset](138-rdc-reset/readme.md) | done | r197 ID control responds, primary RDC all zero after independent resets. |
| 139 | [rdc-pulse](139-rdc-pulse/readme.md) | done | r198 No polarity response with or without reset. Pattern 4 gives aa at D1 position 7 without reset. |
| 140 | [rdc-enable](140-rdc-enable/readme.md) | done | r199 AN26 ID control passes. All primary RDC bytes match r198 with 1f00a high. |
| 141 | [mrr-config](141-mrr-config/readme.md) | done | r200 Repeated MR16 reads 45. MR20 never yields 02 in the AN26 window. |
| 142 | [mrr-interleave](142-mrr-interleave/readme.md) | done | r201 First post-RDC zero follows read order. MR16 stable, MR20 unresolved. |
| 143 | [mrr-dummy](143-mrr-dummy/readme.md) | done | r202 First MR8 after RDC reads 00 and second reads 19 at position 32 on D0/D2 of both ranks. |
| 144 | [mr14-toggle](144-mr14-toggle/readme.md) | done | r203 MR14 verified 28→29→28 on both channels and ranks. RDC unchanged. |
| 145 | [rdc-isolated](145-rdc-isolated/readme.md) | done | r204 Five isolated MRWs with 1 µs waits reproduce all 4096 primary RDC bytes of r203. |
| 146 | [rdc-paired](146-rdc-paired/readme.md) | done | r205 Pattern 4 response confined to odd D1 DQ lanes on both ranks. |
