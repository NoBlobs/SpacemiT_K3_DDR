.. SPDX-License-Identifier: GPL-2.0-or-later

SpacemiT 2022.10 tree (experiments 000–026)
===========================================

Before the move to mainline [:exp:`027`] the experiments ran on SpacemiT's
U-Boot 2022.10 fork, packaged as ``FSBL.bin``: the ``k3-free-ddr-fw``
branch (based on ``k3-br-v1.0.y``) of
``https://github.com/NoBlobs/u-boot_SpacemiT_K3``, checked out next to this
repository (``../u-boot_SpacemiT_K3``). ``make fsbl`` and
``tools/build_fsbl.sh`` still build it. The record is kept because the
experiments cite it and because some hooks (plan B verification, read-eye
scan, RdDQS probe, probe-firmware dumps) are not ported to mainline yet.
For reference, ``U-Boot/u-boot-spacemit`` and ``U-Boot/u-boot-downstream``
(+ ``u-boot-downstream-patches``) hold the SpacemiT tree and its 2022.10
base.

DDR code flow
-------------

All DDR code lives in ``drivers/ddr/spacemit/k3/``. Per controller,
``init_snps_lp5_ddrc()`` (``lpddr5_init.c``):

#. DDRC timing/DFI/address-map setup, DCLK release, ``dfimisc = 0x00010014``;
#. ``phyinit_lp5_pre_training()``: the PHY tables ``lp5_pre_train_table[]``
   with topology and I/O overrides (``lpddr_training_table_init()``); one
   entry is the IMEM image (``0x50000``), another the DMEM table at
   ``0x58000``; then ``0x584d2``–``0x5ffff`` is cleared;
#. ``pwrctl |= 1 << 11``, mux = 1, ``MICRO_RESET`` 9, 1, 0;
#. ``major_message_all()`` until ``0x07``;
#. ``MICRO_RESET = 1``, mux = 0, ``phyinit_lp5_training()`` (post-run table),
   ``save_snps_ddrc_training_result()`` (message, ``phypara``, ACSM);
#. DDRC activation and port enable.

``spacemit_ddr_probe()`` (``ddr_init.c``) picks quickboot vs. training, runs
both controllers, then ``test_pattern()`` on DRAM. U-Boot proper saves a
valid ``DDRT`` envelope found in ``DDR_TRAINING_INFO_BUFF`` to the boot
private partition (``save_ddr_training_info()``), so every experiment path
clears the 128-byte header of that buffer before leaving the SPL
[:exp:`014`].

Kconfig (``drivers/ddr/spacemit/k3/Kconfig``)
---------------------------------------------

``K3_DDR_LP5_FREE_FW``, ``K3_DDR_LP5_FREE_FW_PREFIX``
   use the free firmware (``<prefix>.imem.bin``/``.dmem.bin``); requires
   ``K3_DDR_LPDDR4X=n`` and not ``DDR_TRAINING_UPDATE_FSBL``.
``K3_DDR_PMU_MBOX_LOG``, ``K3_DDR_PMU_MBOX_TIMEOUT_MS``
   logging mailbox receiver (:doc:`mailbox-host`), bound for each wait
   (default 30000 ms).
``K3_DDR_PMU_STOP_AFTER_FW``, ``K3_DDR_PMU_HOST_DUMP``, ``K3_DDR_PMU_COMPARE_DUMP``
   probe experiments: stop after the PMU run without activating the DDRC;
   print or compare the host's ``phypara``/ACSM read-out
   (``tools/dump_extract.py``).
``K3_DDR_REF_ENVELOPE``, ``K3_DDR_REF_ENVELOPE_PATH``
   embedded reference envelope as fixture, sampled memory test, halt.
``K3_DDR_REF_QUICKBOOT``
   host-assisted quickboot (the flow of :doc:`quickboot-host`).
``K3_DDR_REF_BOOT``
   continue to U-Boot when the memory test is clean [:exp:`014`].
``K3_DDR_REF_EYESCAN``
   read-eye scan [:exp:`015`]: for each ``0x01<r><l>4e``/``4f`` of both
   PHYs writes 0, 2, …, 126, reads 4 KiB of each of 64 pre-written blocks,
   restores the trained value; one ``ES`` line per CSR
   (``tools/eyescan_stats.py``).
``K3_DDR_REF_PROBE``
   second PMU run with the RdDQS probe (``MR12`` byte 0 = ``0xa5``)
   [:exp:`016`].
``K3_DDR_FREE_SEQ_CTRL``
   override ``SequenceCtrl`` at DMEM ``0x58008`` during pre-training
   (plan B: ``0x1001``, DevInit + LPCA) [:exp:`025`].
``K3_DDR_FREE_VERIFY``, ``K3_DDR_FREE_EYESCAN``, ``K3_DDR_FREE_BOOT``
   after independent training: DDRC activation, memory test and
   ``test_pattern()``, header cleared, halt; optional read-eye scan or
   boot.

Earlier variant: ``K3_DDR_REF_ENVELOPE`` without ``K3_DDR_REF_QUICKBOOT``
ran a full DevInit and then ``k3_ref_restore_training_result()`` wrote the
saved result with the keep-live / blocklist rules of :dc:`11`
[:exp:`011`, :exp:`012`; 3 clean boots of 10].

Code changes
------------

``lpddr5_free_fw.S``
   ``.incbin`` of both images as ``phy_init_config`` linear tables
   (IMEM base ``0x50000``, DMEM base ``0x5a000``).
``lpddr5_pre_training_table.c``
   the vendor firmware arrays compiled out; the IMEM slot points to the
   free image.
``lpddr5_init.c``
   DMEM image after the DMEM clear; a non-``0x07`` result aborts the
   controller.
``ddr_init.c``
   forces the training path (the vendor quickboot image is never run) and
   halts if any PMU run failed.
``lpddr_common.c``
   the logging, bounded mailbox receiver.
``lpddr5_ref_env.S``, ``lpddr_training_result.c``
   fixture and restore code (``k3_ref_*``, ``k3_qb_*``).

Fragments and build
-------------------

``configs/k3_freefw*.config`` in that tree: ``k3_freefw`` (training),
``_probe``, ``_csrdump``, ``_verify``, ``_planb``, ``_refenv``,
``_refenv_e1``, ``_qb_e1`` (013, 018, 019, 026), ``_qb_e1_boot`` (014),
``_qb_e1_eyescan`` (015), ``_qb_e1_probe`` (016, 017, 019).

.. code-block:: sh

   make fsbl FW=train FSBL_FRAG=configs/k3_freefw_qb_e1.config
   SERIAL_PORT=/dev/ttyUSB1 tools/bench.sh build/fsbl-train/FSBL.bin qb-run 120 halting

``tools/build_fsbl.sh`` builds **in tree** (the vendor packaging in
``board/spacemit/k3/config.mk`` only supports that), merges the fragment,
sets ``K3_DDR_LP5_FREE_FW_PREFIX`` and copies ``FSBL.bin``, ``.config``,
the revision and SHA-256 sums to ``build/fsbl-<fw>/``. Its host tools need
the ``openssl-3`` compatibility package (OpenSSL 4 removed the ENGINE API).
