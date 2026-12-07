<!-- SPDX-License-Identifier: GPL-2.0-or-later -->
# U-Boot

The project targets **mainline U-Boot**: the free DDR PMU firmware runs in
the SPL of `u-boot-upstream` with the community K3 series and our patches
on top. The SpacemiT 2022.10 tree is kept only as a reference.

| Path | What |
|---|---|
| `u-boot-upstream/` | submodule: mainline U-Boot, pinned at `3257d2b37be`; never edited by hand |
| `u-boot-upstream-patches/` | patches applied to `u-boot-upstream`: community series, our series (DDR firmware, UFS, USB fastboot, DisplayPort video), a mainline fastboot fix and development-only patches; see its `README.md` |
| `configs/` | config fragments for board tests, merged on top of `spacemit_k3_defconfig` |
| `logs/` | board logs of U-Boot work that is not the DDR firmware (storage, USB boot, SPL layout, video, GRUB) |
| `opensbi-upstream/` | submodule: upstream OpenSBI, builds `fw_dynamic.bin` for `u-boot.itb` (K3 supported upstream) |

Reference only (not built, not patched):

| Path | What |
|---|---|
| `u-boot-spacemit/` | submodule: SpacemiT U-Boot, branch `k3-br-v1.0.y` |
| `u-boot-downstream/` | submodule: upstream U-Boot at `v2022.10`, the commit SpacemiT forked from |
| `u-boot-downstream-patches/` | SpacemiT changes as one patch per file (`u-boot-downstream` → `u-boot-spacemit`) |

DDR experiments `000`–`026` ran on a fork of the SpacemiT tree
(`NoBlobs/u-boot_SpacemiT_K3`, branch `k3-free-ddr-fw`, built by
`make fsbl`); from `027` on they use mainline. See
`../docs/uboot-spl/spacemit-tree.rst`.

Logs about the DDR firmware itself are in `../logsRefs/`.

All paths in this directory are relative to the repository. Apply and
build steps: `u-boot-upstream-patches/README.md` and
`../docs/uboot-spl/build-and-stage.rst`.
