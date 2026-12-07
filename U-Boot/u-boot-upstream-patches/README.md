<!-- SPDX-License-Identifier: GPL-2.0-or-later -->
# Patches for mainline U-Boot (SpacemiT K3)

Source of truth for the K3 support used with `../u-boot-upstream`
(pinned at `3257d2b37be`, v2027.01-rc3-63). The submodule is never edited
by hand: apply the patches, build, test.

| Directory | What | Upstream |
|---|---|---|
| `patches-community/` | series from the U-Boot list, whole and in dependency order: `pinctrl/` GPIO and pinctrl in SPL (Anand Moon, v3, 13 patches), `ddr/` K3 LPDDR5 SPL (Junhui Liu, v2, 5 patches), `spl-nor/` boot from SPI NOR (Yixun Lan, v1, 5 patches; `0004` and `0005` rebased onto DDR v2, defconfig context only), `boot-dev/` extend SPL boot support (Junhui Liu, v1, 4 patches); each `0000` is the cover letter | posted by their authors |
| `patches-ddr/` | **our series** (cover letter + 4 patches): PMU firmware cross compiled in the U-Boot build by default (`drivers/ram/spacemit/k3/pmu-fw` → symlink to this project's `src/`) or taken as external `lpddr5_imem.bin` / `lpddr5_dmem.bin` blobs; `base-commit` = the community series | **not ready** (see the notes in the cover letter and patch 2) |
| `patches-ufs/` | **our series, ready to send**: cover letter + 6 patches, `base-commit` = the community series | to send |
| `patches-usb/` | **our series**: SPL loads the next stage over USB fastboot on the BootROM download port, U-Boot proper flashes the SPI NOR over fastboot (cover letter + 5 patches); on top of `patches-ufs` (defconfig context only), needs `boot-dev/` | to send |
| `patches-video/` | **our series**: DisplayPort video output (cover letter + 9 patches): K3 PLL1 clock fix, power domains, DPU and DP drivers, DT, Pico ITX USB-C DP; on top of `patches-usb` (defconfig/doc context only) | to send |
| `patches-fastboot/` | one fix for mainline fastboot (`fb_block.c` tests `!dev_desc` instead of `!*dev_desc`); based on plain mainline, independent of everything else | to send |

## Apply

```sh
cd U-Boot/u-boot-upstream
# always start again from the pinned upstream commit: no local branches,
# nothing left over from an earlier apply
git am --abort 2>/dev/null
git checkout -f --detach 3257d2b37be
git clean -fd
git am ../u-boot-upstream-patches/patches-community/pinctrl/000[1-9]-*.patch \
       ../u-boot-upstream-patches/patches-community/pinctrl/001[0-3]-*.patch \
       ../u-boot-upstream-patches/patches-community/ddr/000[1-5]-*.patch \
       ../u-boot-upstream-patches/patches-community/spl-nor/000[1-5]-*.patch \
       ../u-boot-upstream-patches/patches-community/boot-dev/000[1-4]-*.patch
# in this order: ufs, usb and video each sit on the one before (context only)
git am ../u-boot-upstream-patches/patches-ddr/000[1-4]*.patch
git am ../u-boot-upstream-patches/patches-ufs/000[1-6]*.patch
git am ../u-boot-upstream-patches/patches-usb/000[1-5]*.patch
git am ../u-boot-upstream-patches/patches-video/000[1-9]*.patch
# development only:
find ../u-boot-upstream-patches/patches-experimental -name '*.patch' | sort | xargs -n1 git apply
```

## The `patches-ddr` series

1. `ram: spacemit: k3: Load an optional DMEM image for the PMU firmware` — optional `lpddr5_dmem.bin` binman blob, loaded at PHY `0x5a000` after the pre-training table (which ends at `0x584d2`); IMEM-only images (SpacemiT) keep working.
2. `ram: spacemit: k3: Add the free PMU firmware source` — `drivers/ram/spacemit/k3/pmu-fw`, a symlink to `../../../../../../src`, so the firmware source is not duplicated. **Change before upstream submission**: the link points outside the U-Boot tree; it has to become a real directory (a copy of `src/`, or a `git subtree`).
3. `ram: spacemit: k3: Cross compile the PMU firmware code` — `SPL_SPACEMIT_K3_DDR_FW_BUILD` (**default**): the U-Boot build runs `pmu-fw/pmu-fw.mk` with `SPL_SPACEMIT_K3_DDR_FW_CROSS_COMPILE` (default `arc-elf32-`) and writes both images to the top of the build directory; `SPL_SPACEMIT_K3_DDR_FW_EXTERNAL` packs prebuilt images.
4. `doc: spacemit: k3: Document the PMU firmware choice`.

`src/` is self-contained (`src/pmu-fw.mk`, generated files in `src/gen/`);
the project `Makefile` includes `src/pmu-fw.mk`, so both builds use the
same flags and give the same bytes. The default build needs an ARCv2
toolchain with the configured prefix in `PATH`.

Checks: every patch builds on its own with `spacemit_k3_defconfig`
(0 errors, 0 warnings; with the ARC toolchain in `PATH` from patch 3 on);
`checkpatch.pl` 0 errors (MAINTAINERS reminder on patch 2, covered by
`N: spacemit`); board test `logsRefs/029` (r50).

## The `patches-ufs` series

1. `clk: spacemit: k3: Add UFS reference clock` — `CLK_APMU_UFS_REFCLK` was in the binding but not in the driver.
2. `riscv: spacemit: k3: Implement D-cache range operations in SPL` — the generic helpers are no-ops in SPL (no Zicbom block size) while the D-cache is on; UFS DMA read stale descriptors (`OCS 0xf`).
3. `riscv: Add BOOT_DEVICE_UFS` — needed by `spl_ufs.c` on RISC-V.
4. `ufs: Add SpacemiT K3 UFS host controller driver` — `drivers/ufs/ufs-spacemit.c`, `CONFIG_UFS_SPACEMIT`, compatible `spacemit,k3-ufshc`, clocks `core` / `ref_clk`; uses the UFS core unchanged. **GPL-2.0** (the SpacemiT original is GPL-2.0 OR MIT; GPL-2.0 is one of its options, "or later" was not granted).
5. `riscv: dts: spacemit: k3: Add the UFS host controller` — UFS node in `spacemit-k3-u-boot.dtsi` (not yet in the upstream `k3.dtsi`).
6. `configs: spacemit_k3: Enable UFS`.

Checks: every patch builds on its own with `spacemit_k3_defconfig`
(0 errors, 0 warnings); `checkpatch.pl` gives 0 errors; remaining notes are
two false-positive CHECKs on `%0` in inline asm (patch 2, same style as
`arch/riscv/lib/cache.c`) and the MAINTAINERS reminder (patch 4, covered by
`N: spacemit`). Board test: `U-Boot/logs/mainline-spi-ufs-patches` (r48, r49).

## The `patches-usb` series

1. `riscv: dts: spacemit: k3: Add the USB3 port A controller` — DWC3 at `0xcad00000` and USB2 PHY at `0xcad20000` (the BootROM download port, not in the upstream `k3.dtsi`) in `spacemit-k3-u-boot.dtsi`, `peripheral`, high-speed, `bootph-pre-ram`; placed before the DDR controller (address order), so the hunk does not touch the UFS one. Drivers (`dwc3-generic`, `phy-k1-usb2`) are already in mainline.
2. `riscv: spacemit: k3: spl: Load the next stage over USB fastboot` — SPL load method for `BOOT_DEVICE_BOARD` (the BootROM USB mode in `boot-dev/0003`): `fastboot_usb_run()`, then `spl_load()` from `FASTBOOT_BUF_ADDR`.
3. `configs: spacemit_k3: Enable USB fastboot in SPL` — DWC3 gadget, USB2 PHY, `SPL_FASTBOOT` (needs the full printf), IDs `18d1:4ee0`, 128 MiB buffer at `0x110000000`. SPL 247529 B, below the 256 KiB limit.
4. `configs: spacemit_k3: Enable fastboot in U-Boot proper` — `USB_FUNCTION_FASTBOOT` (`fastboot usb 0`) and `FASTBOOT_FLASH` with the SPI NOR provider (`FASTBOOT_FLASH_SPI`, the only one available, so the Kconfig default); regions come from `fastboot_raw_partition_<name>="<offset> <size>"` environment variables. The block provider (UFS through `scsi`) was considered: the provider is a single choice, and `fb_block.c` checks `!dev_desc` instead of `!*dev_desc`, so it would crash on an unscanned SCSI bus.
5. `doc: spacemit: k3: Boot U-Boot over USB with the U-Boot SPL` — the Pico-ITX test steps stage `spl/u-boot-spl-mkimage.bin` instead of the vendor `FSBL.bin`; fastboot in U-Boot proper with a raw SPI NOR region.

Checks: every patch builds on its own with `spacemit_k3_defconfig`
(0 errors, 0 warnings); `checkpatch.pl` 0 errors, one WARNING (`#if` around
`SPL_LOAD_IMAGE_METHOD`) and one CHECK (no blank line before it), both the
usual style of `common/spl/*.c`. Board test of the same code before it was
split into patches: `U-Boot/logs/spl-fastboot-uboot` (r56); the exact
series (patches 1–4; patch 5 only fixed the doc example offset afterwards)
in r61: USB chain to the U-Boot prompt, `fastboot flash` of the last 64 KiB
of the 8 MiB NOR verified with crc32 and restored to its original content.

## The `patches-video` series

1. `clk: spacemit: k3: Keep the PLL1 outputs of the CPU and bus clocks running` — the PLL1 output gates (1228.8 … 245.76 MHz) feed the CPU clusters, CCI and AXI but nobody enables them; reparenting the DPU `mclk` gated `pll1_d4_614p4` and stopped the board. Marked `CLK_IS_CRITICAL`.
2. `dt-bindings: power: Add SpacemiT K3 power domain IDs` — copy of the header of Yixun Lan's Linux series v5 (<https://lore.kernel.org/all/20261118-04-k3-pm-support-v5-0-42394acdf3e3@kernel.org/>), until it reaches `dts/upstream`.
3. `power: domain: Add SpacemiT K3 power domain driver` — bound to the APMU node like the reset driver; sequences from the Linux driver.
4. `video: spacemit: Add K3 display controller driver` — DPU (`spacemit,k3-dpu`): power, resets, clocks, mode from the display at the end of its port, one ARGB8888 layer; register sequence from the SpacemiT vendor U-Boot (undocumented).
5. `video: spacemit: Add K3 DisplayPort transmitter driver` — Innosilicon DP controller + PHY (`spacemit,k3-dp`): AUX, DPCD, EDID (first mode up to 1920x1080, else 1080p60), link training (lowest rate/lanes that fit, sink's swing/pre-emphasis applied), core and pixel PLLs, MSA.
6. `riscv: dts: spacemit: k3: Describe display controller 1 and DP1` — `arch/riscv/dts/spacemit-k3-display.dtsi` (a board includes it: `k3-pico-itx-u-boot.dtsi` is processed before `spacemit-k3-u-boot.dtsi`); `external_clk` fixed clock so `edp1_pxclk` can take the PHY pixel clock.
7. `riscv: dts: spacemit: k3-pico-itx: Enable the DisplayPort output` — DP over USB-C (alternate mode by the board), HPD on GPIO 24 function 6.
8. `configs: spacemit_k3: Enable the display output` — video, power domains; `stdout`/`stderr` = `serial,vidconsole` in the default environment.
9. `doc: spacemit: k3: Describe the display output of the Pico-ITX`.

Checks: every patch builds on its own with `spacemit_k3_defconfig`;
`checkpatch.pl` 0 errors, 0 checks (MAINTAINERS reminders, covered by
`N: spacemit`; one long URL). Board test: `U-Boot/logs/k3-video-dp` (r62–r70;
r70 is the exact series). No Linux binding exists for the DPU and the DP
transmitter yet.

## The `patches-fastboot` fix

`fastboot: blk: Check the block device returned by blk_get_dev()` — found
while enabling fastboot in U-Boot proper (`patches-usb`); builds with
`qcm6490_defconfig`, the only mainline board with `FASTBOOT_FLASH_BLOCK`;
not run on hardware (K3 uses the SPI NOR provider). Maintainer: Mattijs
Korpershoek (FASTBOOT).

## Community series

Latest versions on lore as of 2026-12-07, applied whole.

1. Anand Moon, "riscv: spacemit: Add GPIO and pinctrl support in SPL" v3
   (13 patches, mostly K1; 05/13 adds `SPL_PINCTRL_SPACEMIT_K1`):
   <https://lore.kernel.org/u-boot/20261127103030.4647-1-linux.amoon@gmail.com/>
2. Junhui Liu, "riscv: spacemit: k3: Add SPL LPDDR5 initialization" v2
   (depends on 1): <https://lore.kernel.org/u-boot/20261203-k3-ddr-v2-0-44ee34164537@pigmoral.tech/>.
   Open review: the EEPROM error path does not fall back to MT62F1G32D2DS
   yet (fix promised for v3).
3. Yixun Lan, "riscv: spacemit: k3: Enable boot with SPI NOR flash" v1
   (`bootph` on QSPI/flash, SPL SPI options, FIT at `0x210000`):
   <https://lore.kernel.org/u-boot/20261122-06-spacemit-k3-spl-nor-v1-0-33beb921011d@kernel.org/>.
   Written against DDR v1; `0004`/`0005` here only drop defconfig context
   that DDR v2 changed. It replaces our former QSPI patch.
4. Junhui Liu, "riscv: spacemit: k3: Extend SPL boot support" v1 (boot
   device from the BootROM, YMODEM, DRAM size to U-Boot proper; depends on
   2 and 3): <https://lore.kernel.org/u-boot/20261203-k3-boot-dev-v1-0-d4170d0250ee@pigmoral.tech/>

## Build (development test)

Fragments in `U-Boot/configs/`, used on top of `spacemit_k3_defconfig` with
`patches-experimental` applied:

- `k3_freeqb_mainline.config`: free PMU firmware, quickboot from the E1
  envelope;
- `k3_freeqb_storage_upstream.config`: the same + SPL SPI NOR / UFS read
  check (`fsl_qspi`, `ufs-spacemit`);
- `k3_freeqb_fastboot.config`: the same without the halt, for the SPL USB
  fastboot of `patches-usb`; grows the SPL to `0x49000` because the free
  quickboot code does not fit in 256 KiB with fastboot
  (`U-Boot/logs/spl-sram-usage`). Boot with `tools/fastboot_chain.py`.
- `k3_free_planb.config`: plan B (`plan.md`, Fase P): free training with
  `SPL_K3_DDR_FREE_SEQ_CTRL=0x1001` (DevInit + LPCA), the normal
  post-training table, then `SPL_K3_DDR_FREE_VERIFY` (memory test, halt)
  and `SPL_K3_DDR_PMU_MBOX_LOG` (mailbox frames for `tools/mbox_decode.py`).

All paths are relative to the repository: the PMU firmware is built with the
default prefix `arc-elf32-`, so the project's ARC toolchain goes in `PATH`;
the envelope path is resolved against the repository through the `pmu-fw`
link. No blob has to be copied. From `U-Boot/u-boot-upstream`:

```sh
export PATH="$(realpath ../../tools/toolchain/arc_gnu_prebuilt_elf32_le_linux_install/arc-multilib-elf32/bin):$PATH"
O=../../build/uboot-ddr-test
make ARCH=riscv CROSS_COMPILE=riscv64-linux-gnu- O=$O DTC=/usr/bin/dtc spacemit_k3_defconfig
scripts/kconfig/merge_config.sh -m -O $O $O/.config ../configs/k3_freeqb_storage_upstream.config
make ARCH=riscv CROSS_COMPILE=riscv64-linux-gnu- O=$O DTC=/usr/bin/dtc olddefconfig < /dev/null
make ARCH=riscv CROSS_COMPILE=riscv64-linux-gnu- O=$O DTC=/usr/bin/dtc BINMAN_ALLOW_MISSING=1 -j$(nproc) < /dev/null
```

`DTC=/usr/bin/dtc` uses the system pylibfdt (no `swig`). With OpenSSL 4
on the host, add `HOSTCFLAGS=-DOPENSSL_ENGINE_STUBS` to the last `make`
(the host tools still use the ENGINE API). Always pass
`< /dev/null`: a Kconfig value with no default otherwise prompts forever.
Stage `$O/spl/u-boot-spl-mkimage.bin` over FDL with `tools/bench.sh`.
