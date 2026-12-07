.. SPDX-License-Identifier: GPL-2.0-or-later

Role of the SPL in this project
===============================

The K3 DDR driver of mainline U-Boot lives in ``drivers/ram/spacemit/k3/``
(community DDR series; SPL only, ``SPL_SPACEMIT_K3_DDR``). The board code
(``board/spacemit/k3/spl.c``) reads the DDR part number from the EEPROM and
probes the ``UCLASS_RAM`` device; ``k3_ddr_probe()`` (``k3_ddr.c``) maps
both controllers, their ``cfg`` and PHY windows, picks the profile of the
part (``k3_ddr_profile.c``), finds the PMU images placed by binman and runs
``k3_ddr_lpddr5_init()`` (``k3_ddr_lpddr5.c``). Per controller:

#. ``k3_lpddr5_ctrl_init()``: DDR PLL and clock (``k3_ddr_clock_init()``,
   ``k3_ddr_ctrl.c``), DDRC timing/DFI/ports, system address regions,
   address map, controller pre-training state;
#. ``k3_lpddr5_phy_train()``:

   * ``k3_ddr_lpddr5_phy_init_table`` with the topology overrides;
   * ``k3_ddr_phy_load_imem()``: the ``lpddr5_imem.bin`` image to PMU IMEM
     (CSR index ``0x50000``);
   * ``k3_ddr_phy_zero_dmem()``, then ``k3_ddr_lpddr5_pre_train_table``
     (message block and parameter area from ``0x58000``);
   * with ``patches-ddr``: ``k3_ddr_phy_load_dmem()``, the optional
     ``lpddr5_dmem.bin`` image at ``0x5a000`` (ARC ``0x80004000``), after
     the table, which ends at ``0x584d2``;
   * ``pwrctl |= 1 << 11``, PMU start, ``k3_ddr_phy_wait_training()``
     (:doc:`mailbox-host`), PMU halt;
   * ``k3_ddr_lpddr5_post_train_table`` with the post-training overrides;

#. ``k3_lpddr5_ctrl_enable()``: DDRC activation and port enable.

Then the SPL reports the size (2 × part size, base ``0x100000000``) and
loads the next stage. There is no saved-result persistence and no
quickboot path in mainline yet; the development quickboot of this project
is in :doc:`quickboot-host`.

What the host tables write
--------------------------

``tools/spl_tables.py`` extracts the PHY CSR writes of the host tables
(skipping the IMEM/DMEM images). Counted on the SpacemiT 2022.10 sources,
from which the mainline ``k3_ddr_lpddr5_tables.c`` is derived (not yet
re-counted there), for dual-rank x16 at 6400 MT/s:

* **pre-training** (``lp5_pre_train_table`` + ``phy_override_pre_seq_lp5_drank_x16_6400``):
  457 registers — group ``0x01`` 324, ``0x02`` 52, ``0x03`` 56, ``0x0c`` 14,
  ``0x09`` 9, ``0x0d`` 2 (including ``0xc00f1``–``0xc00ff``);
* **post-training** (``lp5_train_table`` + ``phy_override_seq_lp5_drank_x16_6400``),
  applied after the PMU run: 4047 registers — ACSM SRAM ``0x41000``–``0x410b7``
  and ``0x41388``–``0x41c57`` (2440), ``0x9002e``–``0x9050d`` and
  ``0x9070c``–``0x9071b`` (1317 in group ``0x09``), group ``0x02`` 175, ``0x07``
  73, plus a few control registers (``0xd0000 = 1``, ``0xd00e7 = 0x0600``,
  ``0xc0080 = 2``).

So the mission-mode ACSM program is supplied by the host after training; during
the PMU run the ACSM SRAM still holds power-on data.

What we do **not** use
   the SpacemiT PMU firmware images (``lp5_training_fw*``,
   ``lp5_quickboot_*``, a vendor ``lpddr5_imem.bin``): never opened. The
   binman blob ``lpddr5_imem.bin`` is always this project's image, built by
   the U-Boot build or supplied as an external file (:doc:`integration`).
