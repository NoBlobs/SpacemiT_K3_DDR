.. SPDX-License-Identifier: GPL-2.0-or-later

=============
U-Boot SPL
=============

The first-stage loader is the host side of the PMU contract: it prepares
clocks, DDRC and PHY, loads the PMU firmware, services the mailbox and
activates the controllers.

The project targets **mainline U-Boot**:

* tree: ``U-Boot/u-boot-upstream`` (submodule pinned at ``3257d2b37be``,
  v2027.01-rc3-63), never edited by hand;
* K3 SPL and LPDDR5 driver: the community series in
  ``U-Boot/u-boot-upstream-patches/patches-community/`` (Junhui Liu's DDR
  series, SPI NOR boot, SPL boot devices);
* the free firmware in that driver: our series ``patches-ddr``;
* development hooks (host-assisted quickboot, memory test):
  ``patches-experimental``;
* image: ``spl/u-boot-spl-mkimage.bin``, staged over the BootROM FDL mode
  like the old ``FSBL.bin``.

The patch set, its order and the build commands are in
``U-Boot/u-boot-upstream-patches/README.md``; board logs of the non-DDR
U-Boot work (storage, USB fastboot, video) are in ``U-Boot/logs/``.

Experiments :exp:`000` to :exp:`026` used the SpacemiT 2022.10 tree
(``FSBL.bin``) before the move to mainline [:exp:`027`, :exp:`029`]; that
integration is kept as a record in :doc:`spacemit-tree`.

.. toctree::
   :maxdepth: 1

   role
   integration
   mailbox-host
   quickboot-host
   build-and-stage
   spacemit-tree
