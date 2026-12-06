// SPDX-License-Identifier: GPL-2.0-or-later
/* Copyright (C) 2026 Thalles Campagnani */
/*
 * MxRdLat (SequenceCtrl[9]) — Maximum Read Latency calibration (docsClean/07).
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

enum train_status stage_mxrdlat(struct train_ctx *c)
{
	uint32_t pb = (c->pstate & 0x80u) ? 0u : (((uint32_t)c->pstate & 1u) << 20);
	uint8_t ps = c->pstate & 0x0fu;
	uint8_t shift = delay_shift(csr_rd(0xc0080u));
	uint8_t ratio = MB_GET(DfiFreqRatio);
	uint8_t margin = MB_GET(DFIMRLMargin);
	uint16_t b0 = csr_rd(DB_CSR(pb, 0, 0, 0xb0));
	uint16_t bd = csr_rd(DB_CSR(pb, 0, 0, 0xbd));
	uint16_t lat = (ratio == 4) ? 0x0010u : 0x000cu;
	uint16_t cand;
	uint32_t polls = 0;

	(void)b0;
	(void)bd;
	csr_wr(DB_CSR(pb, 0xf, 0, 0xb9), 1);
	csr_wr(DB_CSR(pb, 0xf, 0xf, 0xb0), ratio == 4 ? 0x34u : 0x30u);
	csr_wr(0x2f00du, 0);

	if (!acsm_load_burst_p0(ps, c->cs_a & 1u ? 1u : 2u)) {
		for (cand = 0x0cu; cand <= 0x18u; cand++) {
			unsigned int d, ok = 1;

			csr_wr(0x7f011u, cand);
			if (acsm_run_oneshot(ps, 200, 219, 0x0003u, shift, &polls))
				break;
			for (d = 0; d < 4; d++) {
				if (csr_rd(DB_CSR(pb, d, 0, 0xb7)) != 0)
					ok = 0;
			}
			csr_wr(DB_CSR(pb, 0xf, 0, 0xbb), 0x03ffu);
			csr_wr(DB_CSR(pb, 0xf, 0, 0xbb), 0);
			if (ok) {
				lat = cand;
				break;
			}
		}
	}

	lat = (uint16_t)(lat + margin);
	csr_wr(0x7f011u, lat);
	csr_wr(0x7f060u, ratio == 4 ? 0x008cu : 0x000cu);
	csr_wr(0x90813u, (uint16_t)((csr_rd(0x20315u) << 8) | 1u));
	csr_wr(DB_CSR(pb, 0xf, 0, 0xb0), 0);
	csr_wr(DB_CSR(pb, 0xf, 0, 0xb9), 0);
	log_words(0, LOG_ID_ASSERT, 4, 0x900u, lat, csr_rd(0x70060u), csr_rd(0x90813u));
	return TRAIN_OK;
}
