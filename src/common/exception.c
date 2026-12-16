// SPDX-License-Identifier: GPL-2.0-or-later
/* Copyright (C) 2026 Thalles Campagnani */
/**
 * Fatal exception path.
 *
 * Keeps a copy of the cause in the firmware's own ``.bss`` (readable by the
 * host at PHY index ``0x5a000`` + offset), streams it unconditionally and
 * ends with the major message ``0xff``.
 */
/**/
#include <stdint.h>
#include "common/log.h"
#include "hal/mailbox.h"
#include "hal/bcrumb.h"

/**
 * The cause of the last exception, as the host reads it from DMEM: the
 * global variable of the same name, ``fw_diag``, in ``.bss``.
 */
struct fw_diag {
	/** ``FW_DIAG_MAGIC`` once the other fields are valid. */
	uint32_t magic;
	/** Exception cause register (``ECR``). */
	uint32_t ecr;
	/** Exception return address (``ERET``). */
	uint32_t eret;
	/** Exception fault address (``EFA``). */
	uint32_t efa;
	/** Stack pointer at the exception. */
	uint32_t sp;
};

/** ``"DIAG"``: marks :c:struct:`fw_diag` as written. */
#define FW_DIAG_MAGIC	0x44494147u	/* "DIAG" */

/* the record itself (same name as the struct, see above) */
volatile struct fw_diag fw_diag;

/**
 * Record a fatal exception and stop.
 *
 * Called by the exception vector in ``arch/start.S``. Leaves breadcrumbs,
 * fills :c:struct:`fw_diag`, streams the four words with
 * ``LOG_ID_EXCEPTION`` (not filtered by ``HdtCtrl``) and ends with
 * :c:func:`fw_fatal`.
 *
 * Args:
 *     ecr: Exception cause register.
 *     eret: Exception return address.
 *     efa: Exception fault address.
 *     sp: Stack pointer at the exception.
 */
__attribute__((noreturn)) void fw_exception(uint32_t ecr, uint32_t eret,
					    uint32_t efa, uint32_t sp)
{
	uint32_t w[4] = { ecr, eret, efa, sp };

	bcrumb(BC_EXC_ECR_LO, (uint16_t)ecr);
	bcrumb(BC_EXC_ECR_HI, (uint16_t)(ecr >> 16));
	bcrumb(BC_EXC_RET_LO, (uint16_t)eret);
	bcrumb(BC_EXC_RET_HI, (uint16_t)(eret >> 16));
	fw_diag.ecr = ecr;
	fw_diag.eret = eret;
	fw_diag.efa = efa;
	fw_diag.sp = sp;
	fw_diag.magic = FW_DIAG_MAGIC;
	mbox_stream(LOG_ID_EXCEPTION, w, 4);
	fw_fatal();
}
