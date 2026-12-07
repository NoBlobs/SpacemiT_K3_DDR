.. SPDX-License-Identifier: GPL-2.0-or-later

Build and stage
===============

Apply the patches on a clean checkout of the pinned commit (never on top of
an earlier apply, no local branches in the submodule); the exact list and
order is in ``U-Boot/u-boot-upstream-patches/README.md``:

.. code-block:: sh

   cd U-Boot/u-boot-upstream
   git am --abort 2>/dev/null
   git checkout -f --detach 3257d2b37be
   git clean -fd
   git am ../u-boot-upstream-patches/patches-community/...   # see the README
   git am ../u-boot-upstream-patches/patches-ddr/000[1-4]*.patch
   # ufs, usb, video as needed; for the quickboot experiments:
   find ../u-boot-upstream-patches/patches-experimental -name '*.patch' | sort | xargs -n1 git apply

Build out of tree, with the ARC toolchain in ``PATH`` (the U-Boot build
compiles the PMU firmware from ``src/``):

.. code-block:: sh

   export PATH="$(realpath ../../tools/toolchain/arc_gnu_prebuilt_elf32_le_linux_install/arc-multilib-elf32/bin):$PATH"
   O=../../build/uboot-ddr-test
   make ARCH=riscv CROSS_COMPILE=riscv64-linux-gnu- O=$O DTC=/usr/bin/dtc spacemit_k3_defconfig
   scripts/kconfig/merge_config.sh -m -O $O $O/.config ../configs/k3_freeqb_storage_upstream.config
   make ARCH=riscv CROSS_COMPILE=riscv64-linux-gnu- O=$O DTC=/usr/bin/dtc olddefconfig < /dev/null
   make ARCH=riscv CROSS_COMPILE=riscv64-linux-gnu- O=$O DTC=/usr/bin/dtc BINMAN_ALLOW_MISSING=1 -j$(nproc) < /dev/null

Notes
   ``DTC=/usr/bin/dtc`` uses the system pylibfdt (no ``swig``).
   With OpenSSL 4 on the host add ``HOSTCFLAGS=-DOPENSSL_ENGINE_STUBS``
   (the host tools still use the ENGINE API).
   ``BINMAN_ALLOW_MISSING=1`` lets binman finish without OpenSBI when only
   the SPL is needed; for ``u-boot.itb`` build ``fw_dynamic.bin`` from
   ``U-Boot/opensbi-upstream``. Always pass ``< /dev/null``: a Kconfig value
   without a default otherwise prompts forever. Run ``make check && make
   test`` in the repository root first: the firmware in the image is built
   from the same ``src/``.

Outputs
   ``$O/spl/u-boot-spl-mkimage.bin`` — the BootROM image (``mkimage -T
   smtimage``), staged over FDL like the old ``FSBL.bin``;
   ``$O/u-boot.itb`` — U-Boot proper with OpenSBI, for the second stage.

Stage
   SPL only, with the serial log and mailbox decoding:

   .. code-block:: sh

      SERIAL_PORT=/dev/ttyUSB1 tools/bench.sh build/uboot-ddr-test/spl/u-boot-spl-mkimage.bin <run> 60 "halting|U-Boot 20"

   Full chain over USB (BootROM → SPL fastboot → U-Boot proper):
   ``tools/fastboot_chain.py`` (``U-Boot/logs/spl-fastboot-uboot``). Every
   run needs a power cycle into FDL first (:doc:`../hardware/board-access`).

Host toolchain
   ``riscv64-linux-gnu-`` cross compiler for U-Boot; ``arc-elf32-`` from
   ``tools/toolchain/`` for the PMU firmware.

The old ``make fsbl`` target and ``tools/build_fsbl.sh`` build the SpacemiT
tree (:doc:`spacemit-tree`).
