<!-- SPDX-License-Identifier: GPL-2.0-or-later -->
# U-Boot

U-Boot (and OpenSBI) sources and patches used to run the free DDR PMU
firmware of this project on the SpacemiT K3.

| Path | What |
|---|---|
| `u-boot-upstream/` | submodule: mainline U-Boot, pinned at `3257d2b37be`; never edited by hand |
| `u-boot-upstream-patches/` | patches applied to `u-boot-upstream`: community series, our series (DDR firmware, UFS, USB fastboot, DisplayPort video), a mainline fastboot fix and development-only patches; see its `README.md` |
| `configs/` | config fragments for board tests, merged on top of `spacemit_k3_defconfig` |
| `logs/` | board logs of U-Boot work that is not the DDR firmware (storage, USB boot, SPL layout) |
| `opensbi-upstream/` | submodule: upstream OpenSBI, builds `fw_dynamic.bin` for `u-boot.itb` (K3 supported upstream) |
| `u-boot-spacemit/` | submodule: SpacemiT U-Boot, branch `k3-br-v1.0.y` (reference only) |
| `u-boot-downstream/` | submodule: upstream U-Boot at `v2022.10`, the commit SpacemiT forked from |
| `u-boot-downstream-patches/` | SpacemiT changes as one patch per file (`u-boot-downstream` → `u-boot-spacemit`) |

Logs about the DDR firmware itself are in `../logsRefs/`.

All paths in this directory are relative to the repository. Build steps:
`u-boot-upstream-patches/README.md`.
