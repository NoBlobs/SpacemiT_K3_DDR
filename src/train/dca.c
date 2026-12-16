// SPDX-License-Identifier: GPL-2.0-or-later
/* Copyright (C) 2026 Thalles Campagnani */
/**
 * DRAM DCA (``SequenceCtrl[6]``), PHY RdDCA (``[7]``), PHY WrDCA (``[8]``) and
 * DRAM DFE (``[10]``) stages (``docsClean/07``).
 *
 * Only DRAM DCA applies the configured MR30. On the reference profile it
 * converges to ``MR30 = 0`` and may be omitted (``docsClean`` ``fec7e62``).
 */
/**/
#include <stdint.h>
#include "common/msgblk.h"
#include "hal/mmio.h"
#include "hal/timer.h"
#include "train/acsm.h"
#include "train/devinit_calc.h"
#include "train/train.h"

/**
 * Apply the configured ``MR30`` to each populated channel and rank.
 * Publish ``TrainedDRAMDCA_*`` after its MRW succeeds. This applies
 * a preset without a duty-cycle sweep.
 *
 * Args:
 *     c: Training context.
 *
 * Returns:
 *     ``TRAIN_FAIL`` on an MRW error, otherwise ``TRAIN_OK``.
 */
enum train_status stage_dram_dca(struct train_ctx *c)
{
	static const uint16_t dca_off[4] = {
		MB_TrainedDRAMDCA_A0, MB_TrainedDRAMDCA_A1,
		MB_TrainedDRAMDCA_B0, MB_TrainedDRAMDCA_B1,
	};
	uint8_t ps = c->pstate & 0x0fu;
	uint8_t shift = delay_shift(csr_rd(0xc0080u));
	unsigned int r;
	uint32_t polls = 0;

	csr_wr(0x10072u, csr_rd(0x10072u));
	csr_wr(0x1f00au, 0);
	csr_wr(0x2002au, 1);

	for (r = 0; r < 4; r++) {
		static const uint8_t ma = 30;
		uint8_t op = mb_rd8(MB_MR30_A0 + r);

		if (!train_present(c, r))
			continue;
		if (acsm_unit_mrw(ps, shift, r, &ma, &op, 1, &polls))
			return TRAIN_FAIL;
		mb_wr8(dca_off[r], op);
	}

	csr_wr(0x2f0a0u, 1);
	(void)csr_rd(0x20024u);
	csr_wr(0x2f0a0u, 0);
	return TRAIN_OK;
}

/**
 * Reserve the stage for PHY read duty-cycle adjustment.
 * Leave the PHY and message-block results untouched.
 *
 * Args:
 *     c: Training context (unused).
 *
 * Returns:
 *     ``TRAIN_NOT_IMPLEMENTED`` until the measurement is available.
 */
enum train_status stage_phy_rddca(struct train_ctx *c)
{
	(void)c;
	return TRAIN_NOT_IMPLEMENTED;
}

/**
 * Reserve the stage for PHY write duty-cycle adjustment.
 * Leave the PHY and message-block results untouched.
 *
 * Args:
 *     c: Training context (unused).
 *
 * Returns:
 *     ``TRAIN_NOT_IMPLEMENTED`` until the measurement is available.
 */
enum train_status stage_phy_wrdca(struct train_ctx *c)
{
	(void)c;
	return TRAIN_NOT_IMPLEMENTED;
}

/**
 * Reserve the stage for DRAM decision feedback equalization.
 * Leave the PHY and message-block results untouched.
 *
 * Args:
 *     c: Training context (unused).
 *
 * Returns:
 *     ``TRAIN_NOT_IMPLEMENTED`` until the measurement is available.
 */
enum train_status stage_dram_dfe(struct train_ctx *c)
{
	(void)c;
	return TRAIN_NOT_IMPLEMENTED;
}
