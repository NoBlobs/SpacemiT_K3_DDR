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
``SPL_K3_DDR_REF_ENVELOPE``
   path of the ``0x9800``-byte ``DDRT`` envelope embedded as the fixture;
   a relative path is resolved against this repository through the
   ``pmu-fw`` link (for example ``build/envelope/ref6400-fdl-e1.bin``).

Files in ``drivers/ram/spacemit/k3/``:

``k3_ddr_freeqb_data.S``
   ``.incbin`` of the envelope.
``k3_ddr_phypara.{c,h}``
   ``phypara`` serialization order, generated from ``docsClean``
   (``tools/gen_phypara.py --fw``).
``k3_ddr_freeqb.c``
   ``k3_ddr_freeqb_check()`` (envelope size and ``DDRT`` magic, called by
   ``k3_ddr_probe()`` before the init), ``k3_ddr_freeqb_pre_pmu()`` and
   ``k3_ddr_freeqb_post_pmu()`` (called by ``k3_lpddr5_phy_train()``
   around the PMU run; the post-training table is skipped), and
   ``k3_ddr_freeqb_memtest()``.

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
``k3_freeqb_storage_upstream.config``        same + memory test, SPI NOR / UFS read
                                             check, halt [:exp:`029`]
``k3_freeqb_fastboot.config``                same without the halt; SPL grown to
                                             ``0x49000``; next stage over USB
                                             fastboot (``U-Boot/logs/``)
============================================ =======================================

Not ported yet
--------------

The other development hooks of the SpacemiT tree (logging mailbox
receiver, ``K3_DDR_FREE_VERIFY``/``SEQ_CTRL`` used by plan B, read-eye
scan, RdDQS probe, compare dump; :doc:`spacemit-tree`) have no mainline
equivalent yet. Experiments that need them still use that tree until they
are ported into ``patches-experimental``.
