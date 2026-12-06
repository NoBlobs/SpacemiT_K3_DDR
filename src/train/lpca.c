// SPDX-License-Identifier: GPL-2.0-or-later
/* Copyright (C) 2026 Thalles Campagnani */
/*
 * LPCA (SequenceCtrl[12]) — CA/CS group 0x03 setup & MR12 VREF-CA
 * propagation (docsClean/07).
 */
#include <stdint.h>
#include "common/msgblk.h"
#include "hal/mmio.h"
#include "hal/timer.h"
#include "train/acsm.h"
#include "train/devinit_calc.h"
#include "train/train.h"

#define DB_CSR(pb, d, l, xx) \
	(0x10000u | (pb) | ((uint32_t)(d) << 12) | ((uint32_t)(l) << 8) | (xx))

enum train_status stage_lpca(struct train_ctx *c)
{
	static const uint16_t vref_ca_off[4] = {
		MB_TrainedVREFCA_A0, MB_TrainedVREFCA_A1,
		MB_TrainedVREFCA_B0, MB_TrainedVREFCA_B1,
	};
	uint32_t pb = (c->pstate & 0x80u) ? 0u : (((uint32_t)c->pstate & 1u) << 20);
	uint8_t ps = c->pstate & 0x0fu;
	uint8_t shift = delay_shift(csr_rd(0xc0080u));
	unsigned int r, d, l;
	uint32_t polls = 0;

	/* Group 0x03 CA/CS configuration (docsClean/07) */
	csr_wr(0x3f001u, csr_rd(0x30001u) | 0x0004u);
	csr_wr(0x3f002u, csr_rd(0x30002u));
	csr_wr(0x30801u, csr_rd(0x30801u));
	csr_wr(0x30090u, csr_rd(0x30090u));
	csr_wr(0x31090u, csr_rd(0x31090u));
	csr_wr(0x30f01u, csr_rd(0x30f01u));

	/* Propagate MR12 CA VREF unless suppressed by MsgMisc[7] */
	for (r = 0; r < 2; r++) {
		uint8_t mr12_a = mb_rd8(MB_MR12_A0 + r);
		uint8_t mr12_b = mb_rd8(MB_MR12_B0 + r);

		if (c->cs_a & (1u << r)) {
			if (!(MB_GET(MsgMisc) & 0x80u)) {
				static const uint8_t ma12 = 12;

				if (acsm_mrw_burst(ps, shift, 1u << r, &ma12, &mr12_a, 1, &polls))
					return TRAIN_FAIL;
			}
			mb_wr8(vref_ca_off[r], mr12_a);
		}
		if (c->cs_b & (1u << r))
			mb_wr8(vref_ca_off[2u + r], mr12_b);
	}

	/* Clear per-lane training mask CSR[0x01<d><l>80..87] on exit */
	for (d = 0; d < 4; d++)
		for (l = 0; l < 8; l++)
			csr_wr(DB_CSR(pb, d, l, 0x80), 0);

	csr_wr(0x20028u, 1);
	csr_wr(0x2f0a5u, 1);
	csr_wr(0x2f077u, 0);
	return TRAIN_OK;
}
