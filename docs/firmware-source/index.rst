.. SPDX-License-Identifier: GPL-2.0-or-later

=================
Firmware (Source)
=================

Reference of the firmware source, generated from the documentation comments
in ``src/``: every file's purpose, and every function's behaviour, arguments
and return value. The comments are written in the Google style
(``Args:`` / ``Returns:``) and extracted with
`Hawkmoth <https://jnikula.github.io/hawkmoth/>`_, which parses the sources
with libclang. libclang has no ARC target, so the sources are parsed as
freestanding GNU C11 for a 32-bit little-endian target with the include
paths of ``src/pmu-fw.mk``; the firmware itself is built with the ARC GCC.

``arch/start.S`` cannot be parsed by libclang; its comments are extracted by
a small directive in ``conf.py``. The linker script and the build rules are
shown as they are.

For how the pieces fit together, see :doc:`/firmware/index`.

.. toctree::
   :maxdepth: 1
   :caption: Training

   train-main-c
   train-acsm-c
   train-acsm-h
   train-dca-c
   train-devinit-c
   train-devinit_calc-h
   train-eye-h
   train-eye_stream-c
   train-lpca-c
   train-mxrdlat-c
   train-rddqs-c
   train-rxen-c
   train-rxen-h
   train-stages-c
   train-train-h
   train-wrdq-c
   train-wrlvl-c

.. toctree::
   :maxdepth: 1
   :caption: Common code

   common-exception-c
   common-log-c
   common-log-h
   common-msgblk-h
   common-phypara-h

.. toctree::
   :maxdepth: 1
   :caption: Hardware abstraction

   hal-bcrumb-h
   hal-mailbox-c
   hal-mailbox-h
   hal-mmio-h
   hal-timer-c
   hal-timer-h

.. toctree::
   :maxdepth: 1
   :caption: ARC startup and runtime

   arch-aux-h
   arch-libcalls-c
   arch-pmu-ld
   arch-start-s

.. toctree::
   :maxdepth: 1
   :caption: Diagnostic firmware

   probe-main-c
   pllprobe-main-c
   csrdump-main-c
   csrscan-main-c

.. toctree::
   :maxdepth: 1
   :caption: Generated files

   gen-common-msgblk_fields-h
   gen-phypara_fw-c

.. toctree::
   :maxdepth: 1
   :caption: Build rules

   pmu-fw-mk
