.. SPDX-License-Identifier: GPL-2.0-or-later

Board access (bench setup)
==========================

Serial console
   ``/dev/ttyUSB1``, 115200 8N1 (the default of ``tools/bench.sh``; early
   experiments used ``/dev/ttyUSB0``, ``SERIAL_PORT=`` selects it).

USB OTG
   connected to the host; used by the BootROM USB download mode (FDL /
   fastboot) and, with ``patches-usb``, by the SPL and U-Boot proper
   fastboot (USB3 port A).

SPI NOR
   ``w25q64dw``, 8 MiB. Not written by the DDR experiments: every test is a
   RAM staging through the BootROM FDL mode, entered at power-up:

   .. code-block:: sh

      fastboot stage build/uboot-ddr-test/spl/u-boot-spl-mkimage.bin
      fastboot continue

   The mainline SPL has no saved-result support, so it never reads or
   writes an envelope in flash; the quickboot experiments use the fixture
   embedded at build time (:doc:`../uboot-spl/quickboot-host`). The
   fastboot test of ``patches-usb`` wrote the last 64 KiB sector and
   restored it, with permission (``U-Boot/logs/spl-fastboot-uboot``).

Boot chain through USB/FDL (mainline, ``patches-usb``)
   1. BootROM FDL: ``fastboot stage u-boot-spl-mkimage.bin``, ``fastboot
      continue``; the SPL runs DDR init.
   2. SPL fastboot (``18d1:4ee0``): ``fastboot stage u-boot.itb``,
      ``fastboot continue``; the SPL loads it from ``0x110000000``.
   3. U-Boot proper (with OpenSBI from ``U-Boot/opensbi-upstream``) reaches
      the prompt; ``fastboot usb 0`` flashes raw SPI NOR regions.

   ``tools/fastboot_chain.py`` runs these steps with the serial log. The
   SpacemiT-tree chain of :exp:`014` (``FSBL.bin``, U-Boot without OpenSBI)
   is described in :doc:`../uboot-spl/spacemit-tree`.

Storage
   UFS ``KINGSTON TY7B-128`` (119 GiB), GPT with ``ESP``, ``ArchRootFs``,
   ``DebianRootFs``, ``bianbu``; mainline U-Boot boots GRUB from the ESP
   through ``bootflow`` (``U-Boot/logs/``). No NVMe link; no SD or USB
   storage; SPI NOR ``w25q64dw`` (8 MiB).

Recovery
   After a PMU or bus hang only a power cycle recovers the board (done by a
   person), followed by FDL staging again.

   After an SPL run ends (including the deliberate ``hang()`` of the probe
   configuration) the USB device ``361c:1001`` may stay listed by ``fastboot
   devices``, but ``fastboot stage`` blocks: **every run needs a power cycle
   first** (observed 2026-11-15, second staging attempt).

Helper: ``tools/bench.sh`` stages an SPL image (mainline
``u-boot-spl-mkimage.bin`` or a SpacemiT-tree ``FSBL.bin``), captures the
serial log with timestamps and decodes the mailbox stream
(``tools/mbox_decode.py``) when the SPL prints it.
