.. SPDX-License-Identifier: GPL-2.0-or-later

Host-assisted quickboot
=======================

The SPL side of the quickboot experiments on mainline
(``SPL_K3_DDR_FREE_QUICKBOOT``, ``patches-experimental``,
:doc:`integration`). All of it is development code: it uses a reference
training result published in ``docsClean`` as a fixture, tests the memory
and normally halts. The hardware order it follows is in
:doc:`../hardware/quickboot-sequence`; the PMU side is in
:doc:`../firmware/quickboot`. Board test: :exp:`027` (memory test 0 errors
in 2 097 152 words); the same flow on the SpacemiT tree: :exp:`013`,
:exp:`019`, :exp:`026`.

Flow
----

``k3_ddr_probe()``
   ``k3_ddr_freeqb_check()``, before any DDR access:

   * ``SPL_K3_DDR_QB_SPI``: probe the SPI NOR, read the 128-byte header at
     ``SPL_K3_DDR_QB_SPI_OFFSET`` and check the CRC-32 of ``[0x08,
     0x9800)`` against the header (read in 512-byte chunks), then allocate
     one ``0x49a4``-byte record buffer from the early malloc pool (SRAM);
   * ``SPL_K3_DDR_QB_EMBEDDED``: the linked envelope must be ``0x9800``
     bytes;
   * both: magic ``DDRT``, ``cs_num`` (``0x20``) equal to the part's rank
     count; ``data_rate`` (``0x24``) is printed.

   On any failure the probe fails and the SPL stops without touching the
   DDR. Board test of the SPI source: :exp:`034` (memory test 0 errors,
   chain to U-Boot proper).

``k3_lpddr5_phy_train()``, per controller
   1. normal DDRC and PHY setup, pre-training table, IMEM and DMEM images
      (:doc:`role`);
   2. ``k3_ddr_freeqb_pre_pmu()``: (SPI source) the controller's record
      read into the SRAM buffer; the envelope's message block to DMEM with
      ``SequenceCtrl = 1``, ``Quickboot = 1`` and the trained VREF / DFE /
      DCA values copied into ``MR12``, ``MR14``, ``MR15``, ``MR24``,
      ``MR30``; then every ``phypara`` entry written to its CSR in
      serialization order (Pass 1 and 2 of :dc:`11`), with the commit triad
      at each change of CSR group, the ``0x2f052`` pulses, ``0x20090 = 1``,
      ``0x20060 = 3``, ``0xc0086 = 1``;
   3. PMU start, mailbox service until major ``0x07``
      (:doc:`mailbox-host`), PMU halt; the SPL prints
      ``PMU<n> QB run ended: <ret>``;
   4. ``k3_ddr_freeqb_post_pmu()`` instead of the post-training table: Pass 3
      entries written again, ``0x2004e`` kept at the value the PMU sampled,
      ``0x2f052`` pulse, ``0x90808/13`` recomputed from ``0x20314/15``,
      commit triad, ``0x20037`` bit 6 cleared, ACSM image written and read
      back, ``0xd00e7 = 0x0600``, ``0xc0080 = 2``, ``0xd0000 = 1``;

``k3_lpddr5_ctrl_enable()``
   DDRC activation as in the normal flow.

Entries not written in step 2: ``0xc0080``, the ``0xd0xxx`` block and the
eight runtime controls ``0x20020/27/28/2a/31/41/60/78``. ``qb_pass()``
classifies each CSR as Pass 1, 2 or 3 of :dc:`11`; group ``0x01`` offsets
in none of its lists are treated as Pass 1.

``k3_ddr_probe()``, after both controllers
   ``k3_ddr_memtest()`` from ``0x102000000``; on errors the SPL halts,
   otherwise it loads the next stage.

``spl_board_init()`` (with ``SPL_BOARD_INIT``)
   the read-only SPI NOR / UFS check, then ``hang()``
   (``k3_freeqb_storage_upstream.config``).

Memory test
-----------

``k3_ddr_memtest()`` (``k3_ddr_memtest.c``, also used by
``SPL_K3_DDR_FREE_VERIFY``) writes and reads back 64 KiB every 256 MiB
from ``0x102000000`` over the whole part (64 blocks for 16 GiB), with the
address as pattern and then its complement. It prints the error count, how
many wrong words change on a second read, errors per block and per data
bit, and the first 24 failing words (``memtest:`` lines). The SPL runs
with the D-cache on: each write pass is flushed to DRAM and the line is
invalidated before the re-read, so both reads come from the DRAM. The per-block and per-bit counts are what identify a rank, a byte
lane or a single bit (:doc:`../hardware/dq-data-path`). It is a sampled
test, not a full memory test.

The SPL tiny ``printf`` has no ``%llu``/``%llx``: 64-bit values are printed as
two ``%08x`` halves or as ``unsigned long`` with ``%lx``.

Persistence
-----------

The SPL only reads the saved result. Nothing writes it automatically yet:
the envelope at ``bootinfo + 0x10000`` is written by hand from U-Boot proper
(``fastboot_raw_partition_<name>="0x10000 0xa000"`` and ``fastboot flash``,
``patches-usb``). In the SpacemiT software U-Boot proper saves the envelope
the SPL left in ``DDR_TRAINING_INFO_BUFF`` after a full training
(:doc:`spacemit-tree`), which is why the SPL there cleared its header in
every experiment [:exp:`014`].

Fixture
-------

.. code-block:: sh

   python3 tools/gen_ref_envelope.py docsClean/appendix-reference-envelope-fdl-e1.md \
           build/envelope/ref6400-fdl-e1.bin

The build command is in :doc:`build-and-stage`.
