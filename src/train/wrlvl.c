// SPDX-License-Identifier: GPL-2.0-or-later
/* Copyright (C) 2026 Thalles Campagnani */
/*
 * WrLvl (SequenceCtrl[1]) — Write Leveling (WCK/CK alignment, docsClean/07).
 */
#include <stdint.h>
#include "common/log.h"
#include "common/msgblk.h"
#include "hal/mmio.h"
#include "hal/timer.h"
#include "train/acsm.h"
#include "train/devinit_calc.h"
#include "train/train.h"

#define DB_CSR(pb, d, l, xx) \
	(0x10000u | (pb) | ((uint32_t)(d) << 12) | ((uint32_t)(l) << 8) | (xx))

enum train_status stage_wrlvl(struct train_ctx *c)
{
	uint32_t pb = (c->pstate & 0x80u) ? 0u : (((uint32_t)c->pstate & 1u) << 20);
	uint8_t ps = c->pstate & 0x0fu;
	uint8_t shift = delay_shift(csr_rd(0xc0080u));
	uint8_t ratio = MB_GET(DfiFreqRatio);
	uint16_t max_dly = (uint16_t)(ratio ? ((uint32_t)ratio << 6) : 256u);
	uint16_t s42 = csr_rd(0x20042u), s44 = csr_rd(0x20044u), s3f = csr_rd(0x2003fu);
	uint16_t s57 = csr_rd(0x20057u), s7f[4];
	uint16_t d, r, v, off;

	for (off = 0; off < 4; off++)
		s7f[off] = csr_rd(0x70028u + off);

	csr_wr(0x70011u, 0);
	csr_wr(0x20042u, 1);
	csr_wr(DB_CSR(pb, 0xf, 0, 0xb0), 0x0008u);
	csr_wr(DB_CSR(pb, 0xf, 0, 0xb1), 0x0040u);
	csr_wr(0x2f057u, 0x00aau);
	csr_wr(0x20041u + ps, 1);
	csr_wr(0x2002au, 1);
	csr_wr(0x2003fu, (uint16_t)(s3f | 0x1800u));
	csr_wr(DB_CSR(pb, 0xf, 0, 0xa7), 0);
	csr_wr(DB_CSR(pb, 0xf, 0xf, 0xbe), 1);
	for (off = 0x28u; off <= 0x2bu; off++)
		csr_wr(0x7ff00u | off, 0xffffu);

	for (r = 0; r < 2; r++) {
		static const uint8_t ma18 = 18;
		uint8_t mr18_orig = mb_rd8(MB_MR18_A0 + r);
		uint8_t mr18_wls = (uint8_t)(mr18_orig | 0x08u);
		uint16_t trans[4] = { 0, 0, 0, 0 };
		uint8_t prev[4] = { 0, 0, 0, 0 };
		uint8_t found[4] = { 0, 0, 0, 0 };

		if (!(c->cs_a & (1u << r)) && !(c->cs_b & (1u << r)))
			continue;
		if (acsm_mrw_burst(ps, shift, 1u << r, &ma18, &mr18_wls, 1, 0))
			return TRAIN_FAIL;
		uint16_t orig2a[4];
		for (d = 0; d < 4; d++) {
			orig2a[d] = csr_rd(DB_CSR(pb, d, 0, 0x2au + r));
			csr_wr(DB_CSR(pb, d, 0, 0x2au + r), 0);
		}

		for (v = 0; v < max_dly; v += 2) {
			for (d = 0; d < 4; d++)
				csr_wr(DB_CSR(pb, d, 0xf, 0x2au + r), v);
			csr_wr(0x2f0a0u, 1);
			(void)csr_rd(0x20024u);
			csr_wr(0x2f0a0u, 0);
			for (d = 0; d < 4; d++) {
				uint8_t cur = (uint8_t)(csr_rd(DB_CSR(pb, d, 0, 0xb7)) & 1u);

				if (v > 0 && !found[d] && !prev[d] && cur) {
					trans[d] = v;
					found[d] = 1;
				}
				prev[d] = cur;
			}
			csr_wr(DB_CSR(pb, 0xf, 0, 0xbb), 0x03ffu);
			csr_wr(DB_CSR(pb, 0xf, 0, 0xbb), 0);
		}
		for (d = 0; d < 4; d++) {
			uint16_t res = orig2a[d];

			if (found[d]) {
				res = trans[d];
				if (max_dly)
					res %= max_dly;
				res = (res >= 0x20u) ? (uint16_t)(res - 0x20u) : 0u;
			}
			if (r == 0 && d == 0)
				log_words(0, LOG_ID_ASSERT, 5, 0x100u, found[0],
					  orig2a[0], res, csr_rd(DB_CSR(pb, 0, 0, 0x0cu)));
			csr_wr(DB_CSR(pb, d, 0, 0x2au + r), res);
			if (found[d])
				csr_wr(DB_CSR(pb, d, 0, 0x0cu + r), res);
		}
		if (acsm_mrw_burst(ps, shift, 1u << r, &ma18, &mr18_orig, 1, 0))
			return TRAIN_FAIL;
	}

	if (MB_GET(EnCustomSettings)) {
		uint16_t se0 = MB_GET(LS_TxImpedanceSE0);
		uint16_t se1 = MB_GET(LS_TxImpedanceSE1);

		for (d = 0; d < 2; d++) {
			csr_wr(0x30040u | (d << 12), se0);
			csr_wr(0x30041u | (d << 12), se1);
		}
	}

	for (off = 0; off < 4; off++)
		csr_wr(0x7ff28u + off, s7f[off]);
	csr_wr(0x2f057u, s57);
	csr_wr(DB_CSR(pb, 0xf, 0, 0xb0), 0);
	csr_wr(DB_CSR(pb, 0xf, 0, 0xb1), 0);
	csr_wr(0x2003fu, s3f);
	csr_wr(0x20041u + ps, 0);
	csr_wr(0x20042u, 0);
	csr_wr(0x20044u, 0);
	(void)s42;
	(void)s44;
	return TRAIN_OK;
}
