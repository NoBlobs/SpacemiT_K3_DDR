<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
<!-- Copyright (C) 2026 Thalles Campagnani -->
# U-Boot board logs (not DDR firmware)

Board runs about U-Boot work that is not the free DDR PMU firmware
(storage, boot over USB, SPL layout). DDR firmware logs, and U-Boot patches
for the free DDR firmware, stay in `logsRefs/`. These entries used to be
`logsRefs/028`, `030`, `031`, `032` and `033`; run numbers (rNN) are shared with
`logsRefs/`.

| Directory | Was | Status | Summary |
|---|---|---|---|
| [mainline-spi-ufs-patches](mainline-spi-ufs-patches/readme.md) | logsRefs/028 | done | SPI/UFS patches on mainline needed 10 fixes (patch hunk, mainline API changes, DT names, UFS DT node, missing `CLK_APMU_UFS_REFCLK`, no-op cache ops in K3 SPL); then SPL reads the W25Q64DW consistently and the KINGSTON UFS (HS-G3 ×2, GPT `EFI PART`); then an upstream-ready 6-patch series (`fsl_qspi` instead of `k1x_qspi`, new `ufs-spacemit.c` on the unchanged UFS core) passes the same test (r49) |
| [qspi-patch-alone](qspi-patch-alone/readme.md) | logsRefs/030 | done | `patches-qspi/0001` alone on the community series (fresh clone, no DDR/UFS patches, test read before DRAM init): SPL probes the W25Q64DW and repeated reads match (r51); same tree with the patch reverted gives `-ENODEV` (r52). Needs SPL SPI options that the defconfig does not enable |
| [community-v2-stack](community-v2-stack/readme.md) | logsRefs/031 | done | Latest community series, whole (Anand pinctrl/GPIO v3, Junhui DDR v2, Yixun SPI NOR v1, Junhui boot-dev v1) + our DDR/UFS series: quickboot on both PHYs, 16 GiB, memtest 0 errors, SPI NOR and UFS reads OK (r53) |
| [spl-fastboot-uboot](spl-fastboot-uboot/readme.md) | logsRefs/032 | done | SPL serves fastboot on the BootROM USB port (USB3 port A): U-Boot proper + upstream OpenSBI loaded over USB without writing storage; U-Boot proper sees the UFS (GPT, ESP) and `bootflow` finds `/EFI/BOOT/BOOTRISCV64.EFI` ready (r55, r56); became `patches-usb`, which also flashes the SPI NOR from U-Boot proper over fastboot (r61) |
| [spl-sram-usage](spl-sram-usage/readme.md) | logsRefs/033 | done | SPL SRAM use with SPL fastboot: stack 3136 of 16384 B, early malloc 100928 of 131072 B (63080 B before fastboot); ~40 KiB between BSS and `gd` unused in the community layout, SPL limit raised to `0x49000` (+36 KiB; +40 would overlap `gd`) without touching heap, stack or the PMU firmware room; full fastboot chain OK (r59, r60) |
| [k3-video-dp](k3-video-dp/readme.md) | — | done | DisplayPort video over the Pico ITX USB-C port (alternate mode handled by the board): DPU1 + Innosilicon DP drivers, K3 power domains, PLL1 outputs made critical (reparenting gated a CPU clock parent); 1920x1080 (2.7 Gbps × 2) and 1360x768 (× 1 lane) on a TV through a USB-C to HDMI adapter; became `patches-video` (r62–r70) |
| [k3-grub-boot](k3-grub-boot/readme.md) | — | deferred (GPU work) | GRUB 2.16 from the UFS ESP via `bootflow` (EFI), menu shown on the TV through EFI GOP; vendor 6.18 and mainline 7.4-rc4 boot to init, but the picture breaks: U-Boot's frame buffer is not reserved and, on mainline, the DPU clocks and LCD1 domain are switched off as unused (r71, r72) |
