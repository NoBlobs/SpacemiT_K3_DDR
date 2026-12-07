.. SPDX-License-Identifier: GPL-2.0-or-later

Host mailbox receiver
=====================

Mainline: ``k3_ddr_phy_wait_training()`` (``k3_ddr_phy.c``, community DDR
series).

* every wait on the ``UCT_SHADOW`` empty bit is bounded
  (``read_poll_timeout()``, ``K3_PHY_MSG_TIMEOUT_US``); a timeout returns
  the error and the caller halts the PMU;
* each major message is read from ``UCT_WRITE_ONLY_SHADOW`` and
  acknowledged; for a stream message (``K3_PHY_MSG_STREAM``) the count word
  and that many payload words are read and acknowledged, but not kept;
* the loop ends on ``K3_PHY_MSG_COMPLETE`` (``0x07``, returns 0) or
  ``K3_PHY_MSG_ERROR`` (``0xff``, returns ``-EIO``);
* ``k3_ddr_lpddr5_init()`` stops at the first failing controller, so the
  DDRC ports are never enabled on an untrained PHY.

With ``SPL_K3_DDR_PMU_MBOX_LOG`` (``patches-experimental``) each frame is
printed before it is acknowledged:

.. code-block:: text

   PMU0 M 20 @123456                      major 0x20 at t = 123456 us
   PMU0 S 0810 4: 00000004 ... @123500    stream id 0x0810, 4 payload words

The stream id is the upper half (``0xd0034``) read with the count word;
each payload word is ``0xd0034 << 16 | 0xd0032``. ``tools/mbox_decode.py``
parses these lines; the SpacemiT tree printed the same format
(``K3_DDR_PMU_MBOX_LOG``, :doc:`spacemit-tree`).
