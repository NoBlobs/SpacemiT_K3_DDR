.. SPDX-License-Identifier: GPL-2.0-or-later

Integration of the free firmware
================================

Two layers sit on top of the community K3 series in
``U-Boot/u-boot-upstream-patches/``: ``patches-ddr`` (meant for upstream)
puts the free firmware in the normal driver; ``patches-experimental``
(development only, applied with ``git apply``) adds the quickboot test path.

``patches-ddr``
---------------

``drivers/ram/spacemit/k3/pmu-fw``
   symlink to this repository's ``src/``, so the firmware source is not
   duplicated (it has to become a real directory before submission).
   ``src/pmu-fw.mk`` holds the flags and source lists; the project
   ``Makefile`` includes the same file, so both builds give the same bytes.

Kconfig (``drivers/ram/spacemit/Kconfig``), a choice:

``SPL_SPACEMIT_K3_DDR_FW_BUILD`` (default)
   the U-Boot build runs ``pmu-fw/pmu-fw.mk`` and writes
   ``lpddr5_imem.bin`` and ``lpddr5_dmem.bin`` to the top of the build
   directory, where binman packs them.
``SPL_SPACEMIT_K3_DDR_FW_EXTERNAL``
   pack prebuilt images instead (for example ``build/train/train.imem.bin``
   and ``.dmem.bin`` from ``make``).
``SPL_SPACEMIT_K3_DDR_FW_CROSS_COMPILE``
   prefix of the ARCv2 toolchain, default ``arc-elf32-`` (must be in
   ``PATH``).

Driver: ``k3_ddr_get_firmware()`` also looks up the optional
``lpddr5_dmem`` binman entry; ``k3_ddr_phy_load_dmem()`` writes it at PHY
index ``0x5a000`` (ARC ``0x80004000``) after the pre-training table. An
IMEM-only image still works. The SPL still writes the table's DMEM area at
``0x58000``–``0x584d1``; the free firmware reads only the documented
message block there.

Board test: :exp:`029`.

``patches-experimental``
------------------------

Kconfig:

``SPL_K3_DDR_FREE_QUICKBOOT``
   host-assisted quickboot from a saved training result
   (:doc:`quickboot-host`).
``SPL_K3_DDR_QB_EMBEDDED`` / ``SPL_K3_DDR_QB_SPI`` (choice)
   where the saved result comes from: linked into the SPL (default), or
   read from the SPI NOR at ``SPL_K3_DDR_QB_SPI_OFFSET`` (default
   ``0x10000`` = ``bootinfo + 0x10000``, :dc:`16`) before DDR init, CRC
   checked, one controller record at a time into SRAM; never written by
   the SPL [:exp:`034`].
``SPL_K3_DDR_REF_ENVELOPE`` (with ``QB_EMBEDDED``)
   path of the ``0x9800``-byte ``DDRT`` envelope embedded as the fixture;
   a relative path is resolved against this repository through the
   ``pmu-fw`` link (for example ``build/envelope/ref6400-fdl-e1.bin``).
``SPL_K3_DDR_FREE_SEQ_CTRL`` (hex, 0 = keep the table)
   ``SequenceCtrl`` (DMEM ``0x58008``) for the run, so the firmware runs
   only the selected stages. A single store after the pre-training table
   is ignored (:dc:`06`); the SPL reads the table's message block, changes
   word 8, writes ``0xd0000 = 0`` and the whole block back in increasing
   order from ``0x58000`` (as the quickboot path), then prints
   ``PMU<n> SequenceCtrl 0x...., read back 0x....`` [:exp:`035`]. Plan B
   uses ``0x1001`` (DevInit + LPCA).
``SPL_K3_DDR_FREE_VERIFY``
   after both controllers are enabled (normal post-training table, no
   quickboot), ``k3_ddr_free_verify()`` runs the memory test and halts;
   the place for the plan B software-training steps, which need
   ``struct k3_ddr`` for PHY CSR access. Excludes ``FREE_QUICKBOOT``.
``SPL_K3_DDR_PMU_MBOX_LOG``
   print every mailbox frame in the format of ``tools/mbox_decode.py``
   (:doc:`mailbox-host`).

Files in ``drivers/ram/spacemit/k3/``:

``k3_ddr_freeqb_data.S``
   ``.incbin`` of the envelope (``QB_EMBEDDED`` only).
``k3_ddr_phypara.{c,h}``
   ``phypara`` serialization order, generated from ``docsClean``
   (``tools/gen_phypara.py --fw``).
``k3_ddr_freeqb.c``
   ``k3_ddr_freeqb_check()`` (called by ``k3_ddr_probe()`` before the
   init: opens the source, checks size or CRC, magic and ranks), the SPI
   reader, ``k3_ddr_freeqb_pre_pmu()`` and
   ``k3_ddr_freeqb_post_pmu()`` (called by ``k3_lpddr5_phy_train()``
   around the PMU run; the post-training table is skipped).
``k3_ddr_memtest.c``
   ``k3_ddr_memtest()``, the sampled memory test (:doc:`quickboot-host`);
   each write pass is flushed and a line is invalidated before its
   re-read, because the SPL runs with the D-cache on.
``k3_ddr_verify.c``
   ``k3_ddr_free_verify()``, called at the end of ``k3_ddr_probe()``.
``k3_ddr_phy.c``
   mailbox logging in ``k3_ddr_phy_wait_training()``.
``k3_ddr_lpddr5.c``
   the ``SequenceCtrl`` write and the ``PMU<n> … run ended`` line.

``board/spacemit/k3/spl.c``
   with ``SPL_BOARD_INIT``, ``spl_board_init()`` runs the memory test, a
   read-only SPI NOR / UFS check, and halts; without it the SPL goes on to
   load the next stage.

Fragments
---------

In ``U-Boot/configs/``, merged on top of ``spacemit_k3_defconfig``:

============================================ =======================================
Fragment                                     Use
============================================ =======================================
``k3_freeqb_mainline.config``                free quickboot from envelope E1 [:exp:`027`]
``k3_freeqb_spi.config``                     free quickboot from the envelope in
                                             the SPI NOR, memory test, SPL
                                             fastboot; 256 KiB SPL [:exp:`034`]
``k3_freeqb_storage_upstream.config``        same + memory test, SPI NOR / UFS read
                                             check, halt [:exp:`029`]
``k3_freeqb_fastboot.config``                same without the halt; SPL grown to
                                             ``0x49000``; next stage over USB
                                             fastboot (``U-Boot/logs/``)
``k3_free_planb.config``                     plan B: free training with
                                             ``SequenceCtrl 0x1001``, memory
                                             test, halt; mailbox log
============================================ =======================================

Not ported yet
--------------

From the SpacemiT tree (:doc:`spacemit-tree`): the read-eye scan
(``FREE_EYESCAN``/``REF_EYESCAN``), the RdDQS probe, the stop-after-PMU and
dump hooks of the probe firmwares, and ``FREE_BOOT``. They are ported when an
experiment needs them.
