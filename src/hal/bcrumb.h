/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Copyright (C) 2026 Thalles Campagnani */
/**
 * Bring-up breadcrumbs: 32 halfword slots at ARC ``0x80003f00`` (host PHY
 * index ``0x59f80``-``0x59f9f``).
 *
 * The range is cleared by the host before it releases the PMU and nothing else
 * uses it. The SPL dumps the slots when a PMU run times out.
 */
/**/
#ifndef HAL_BCRUMB_H
#define HAL_BCRUMB_H

#include "hal/mmio.h"

/** ARC address of slot 0. */
#define BCRUMB_BASE	0x80003f00u
/** Number of slots. */
#define BCRUMB_SLOTS	32

/** Slot 0: ``0xc0de``, written by ``_start``. */
#define BC_START	0
/** Slot 1: ``0x0001`` once ``main`` is entered. */
#define BC_MAIN		1
/** Slot 2: mailbox status seen before the first send. */
#define BC_MBOX_ST0	2
/** Slot 3: number of mailbox items fully sent. */
#define BC_MBOX_SENT	3
/** Slot 4: 1 while waiting for a free mailbox, 2 while waiting for the acknowledge. */
#define BC_MBOX_WAIT	4
/** Slot 5: last mailbox status read while waiting. */
#define BC_MBOX_ST1	5
/** Slot 6: ``0xdead`` in the exception path. */
#define BC_EXC		6
/** Slot 7: low half of ``ECR``. */
#define BC_EXC_ECR_LO	7
/** Slot 8: high half of ``ECR``. */
#define BC_EXC_ECR_HI	8
/** Slot 9: low half of ``ERET``. */
#define BC_EXC_RET_LO	9
/** Slot 10: high half of ``ERET``. */
#define BC_EXC_RET_HI	10

/**
 * Write a breadcrumb.
 *
 * Args:
 *     slot: Slot number, ``0 .. BCRUMB_SLOTS - 1``.
 *     v: Value.
 */
static inline void bcrumb(unsigned slot, uint16_t v)
{
	wr16(BCRUMB_BASE + 2 * slot, v);
}

#endif
