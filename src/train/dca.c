// SPDX-License-Identifier: GPL-2.0-or-later
/* Copyright (C) 2026 Thalles Campagnani */
/**
 * DRAM DCA (``SequenceCtrl[6]``), PHY RdDCA (``[7]``), PHY WrDCA (``[8]``) and
 * DRAM DFE (``[10]``) stages (``docsClean/07``).
 *
 * These are placeholders: they write the message-block values (or the
 * resting ``0x0366``) instead of training. On the reference profile DRAM DCA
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
 * Index of a dbyte CSR (pstate bank, dbyte, lane, offset; ``0xf`` = broadcast).
 *
 * Args:
 *     pb: Pstate bank offset.
 *     d: Dbyte.
 *     l: Lane.
 *     xx: Offset.
 */
#define DB_CSR(pb, d, l, xx) \
	(0x10000u | (pb) | ((uint32_t)(d) << 12) | ((uint32_t)(l) << 8) | (xx))

/**
 * DRAM DCA placeholder: send the message-block ``MR30`` to the channel-A ranks
 * and copy it to ``TrainedDRAMDCA_*`` (channel B: copy only), then pulse the
 * channel commit.
 *
 * Args:
 *     c: Training context.
 *
 * Returns:
 *     ``TRAIN_FAIL`` if an MRW one-shot does not complete, else ``TRAIN_OK``.
 */
enum train_status stage_dram_dca(struct train_ctx *c)
{
	static const uint16_t dca_off[4] = {
		MB_TrainedDRAMDCA_A0, MB_TrainedDRAMDCA_A1,
		MB_TrainedDRAMDCA_B0, MB_TrainedDRAMDCA_B1,
	};
	uint32_t pb = (c->pstate & 0x80u) ? 0u : (((uint32_t)c->pstate & 1u) << 20);
	uint8_t ps = c->pstate & 0x0fu;
	uint8_t shift = delay_shift(csr_rd(0xc0080u));
	unsigned int r;
	uint32_t polls = 0;

	(void)pb;
	csr_wr(0x10072u, csr_rd(0x10072u));
	csr_wr(0x1f00au, 0);
	csr_wr(0x2002au, 1);

	for (r = 0; r < 2; r++) {
		static const uint8_t ma30 = 30;
		uint8_t mr30 = mb_rd8(MB_MR30_A0 + r);

		if (c->cs_a & (1u << r)) {
			if (acsm_mrw_burst(ps, shift, 1u << r, &ma30, &mr30, 1, &polls))
				return TRAIN_FAIL;
			mb_wr8(dca_off[r], mr30);
		}
		if (c->cs_b & (1u << r))
			mb_wr8(dca_off[2u + r], mb_rd8(MB_MR30_B0 + r));
	}

	csr_wr(0x2f0a0u, 1);
	(void)csr_rd(0x20024u);
	csr_wr(0x2f0a0u, 0);
	return TRAIN_OK;
}

/**
 * PHY RdDCA placeholder: give every zero read duty-cycle CSR
 * ``0x01<d>0<0x62+r>``/``0x01<d>0<0x64+r>`` the resting value ``0x0366``.
 *
 * Args:
 *     c: Training context.
 *
 * Returns:
 *     ``TRAIN_OK``.
 */
enum train_status stage_phy_rddca(struct train_ctx *c)
{
	uint32_t pb = (c->pstate & 0x80u) ? 0u : (((uint32_t)c->pstate & 1u) << 20);
	unsigned int d, r;

	csr_wr(0x1f007u | pb, 1);
	for (d = 0; d < 4; d++) {
		for (r = 0; r < 2; r++) {
			uint16_t b62 = csr_rd(DB_CSR(pb, d, 0, 0x62u + r));
			uint16_t b64 = csr_rd(DB_CSR(pb, d, 0, 0x64u + r));

			csr_wr(DB_CSR(pb, d, 0, 0x62u + r), b62 ? b62 : 0x0366u);
			csr_wr(DB_CSR(pb, d, 0, 0x64u + r), b64 ? b64 : 0x0366u);
		}
	}
	csr_wr(0x1f007u | pb, 0);
	return TRAIN_OK;
}

/**
 * PHY WrDCA placeholder: does nothing.
 *
 * Args:
 *     c: Training context (unused).
 *
 * Returns:
 *     ``TRAIN_OK``.
 */
enum train_status stage_phy_wrdca(struct train_ctx *c)
{
	(void)c;
	return TRAIN_OK;
}

/**
 * DRAM DFE placeholder: copy ``MR24`` of each present rank to
 * ``TrainedDRAMDFE_*``.
 *
 * Args:
 *     c: Training context.
 *
 * Returns:
 *     ``TRAIN_OK``.
 */
enum train_status stage_dram_dfe(struct train_ctx *c)
{
	static const uint16_t dfe_off[4] = {
		MB_TrainedDRAMDFE_A0, MB_TrainedDRAMDFE_A1,
		MB_TrainedDRAMDFE_B0, MB_TrainedDRAMDFE_B1,
	};
	unsigned int r;

	for (r = 0; r < 2; r++) {
		if (c->cs_a & (1u << r))
			mb_wr8(dfe_off[r], mb_rd8(MB_MR24_A0 + r));
		if (c->cs_b & (1u << r))
			mb_wr8(dfe_off[2u + r], mb_rd8(MB_MR24_B0 + r));
	}
	return TRAIN_OK;
}
