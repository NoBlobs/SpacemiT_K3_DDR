// SPDX-License-Identifier: GPL-2.0-or-later
/* Copyright (C) 2026 Thalles Campagnani */
/*
 * RxEn (SequenceCtrl[2]) — Receive Enable / Read Gate training (docsClean/07).
 */
#include <stdint.h>
#include "common/log.h"
#include "common/msgblk.h"
#include "hal/mmio.h"
#include "hal/timer.h"
#include "train/acsm.h"
#include "train/devinit_calc.h"
#include "train/train.h"

#define NLANES		9u
#define DB_CSR(pb, d, l, xx) \
	(0x10000u | (pb) | ((uint32_t)(d) << 12) | ((uint32_t)(l) << 8) | (xx))

static uint16_t rxen_encode_aa(unsigned int step)
{
	unsigned int coarse = step >> 4;
	unsigned int fine = (step & 0x0fu) << 1;

	return (uint16_t)((coarse << 10) | (fine << 5));
}

enum train_status stage_rxen(struct train_ctx *c)
{
	static const uint8_t pat_ma[4] = { 33, 34, 31, 32 };
	static const uint8_t pat_op[4] = { 0x3c, 0x5a, 0x00, 0x00 };
	uint32_t pb = (c->pstate & 0x80u) ? 0u : (((uint32_t)c->pstate & 1u) << 20);
	uint8_t ps = c->pstate & 0x0fu;
	uint8_t shift = delay_shift(csr_rd(0xc0080u));
	uint8_t ratio = MB_GET(DfiFreqRatio);
	uint16_t rep = acsm_repeat_20027(MB_GET(MsgMisc), MB_GET(BitTimeControl), 1);
	uint8_t mr20_bit0 = mb_rd8(MB_MR20_A0) & 1u;
	unsigned int r, l, d, s;
	uint32_t polls = 0;

	/* Ensure PLL clock mode and pattern generator setup */
	csr_wr(0x200f8u, 0);
	csr_wr(0x200a2u, (uint16_t)((csr_rd(0x200a2u) & 0xfffcu) | 0x0002u));
	csr_wr(0x20090u, 1);
	csr_wr(0x20072u, c->cs_a);
	csr_wr(0x20073u, c->cs_b);
	csr_wr(0x2007au, 0);
	csr_wr(0x2007eu, 0);
	csr_wr(0x2006eu, 0);
	csr_wr(DB_CSR(pb, 0xf, 0, 0x56), 1);
	csr_wr(DB_CSR(pb, 0xf, 0, 0xa7), 0);
	csr_wr(0x200c0u, 0);
	csr_wr(0x200c1u, 0);
	csr_wr(0x20042u, 0);
	csr_wr(0x20044u, 0);
	csr_wr(0x20079u, 0x0040u);
	csr_wr(DB_CSR(pb, 0xf, 0, 0xb3), 1);
	csr_wr(DB_CSR(pb, 0xf, 0, 0xb4), 1);
	csr_wr(DB_CSR(pb, 0xf, 0, 0xb1), 1);
	csr_wr(DB_CSR(pb, 0xf, 0, 0xb0), ratio == 4 ? 0x34u : 0x30u);
	for (d = 0; d < 4; d++)
		csr_wr(DB_CSR(pb, d, 0xf, 0xb5), (8u << 10) | 0x4001u);

	for (s = 0x61; s <= 0x64; s++)
		csr_wr(0x7f000u | s, 0xffffu);
	for (l = 0; l < NLANES; l++)
		for (s = 0x24; s <= 0x2b; s++)
			csr_wr(0x70000u | (l << 8) | s, 0x5a3cu);
	csr_wr(0x7f065u, 0);
	csr_wr(0x7f0d6u, 0x0100u);
	csr_wr(0x7f0d7u, 0x0100u);
	csr_wr(0x7f011u, 0x0016u);
	csr_wr(0x7f060u, ratio == 4 ? 0x0088u : 0x0008u);
	csr_wr(0x3f084u, 0);
	csr_wr(DB_CSR(pb, 0xf, 0, 0x0a), 0);
	csr_wr(0x2002au, 1);
	csr_wr(0x20041u + ps, 1);
	csr_wr(0x20028u, 1);
	csr_wr(0x2f0a5u, 1);
	csr_wr(0x2f077u, 0);
	csr_wr(0x2f0a0u, 1);
	(void)csr_rd(0x20024u);
	csr_wr(0x2f0a0u, 0);

	if (acsm_mrw_burst(ps, shift, 3, pat_ma, pat_op, 4, &polls)) {
		log_words(0, LOG_ID_ASSERT, 3, __LINE__, polls, csr_rd(0x20021u));
		return TRAIN_FAIL;
	}
	{
		static const uint8_t m46 = 46, on = 0x04;

		csr_wr(DB_CSR(pb, 0xf, 0, 0x01), 1);
		if (acsm_mrw_burst(ps, shift, 3, &m46, &on, 1, &polls))
			return TRAIN_FAIL;
		csr_wr(0x2f0a0u, 1);
		(void)csr_rd(0x20024u);
		csr_wr(0x2f0a0u, 0);
	}

	for (r = 0; r < 2; r++) {
		if (!(c->cs_a & (1u << r)) && !(c->cs_b & (1u << r)))
			continue;
		if (acsm_load_burst_p0(ps, 1u << r)) {
			log_words(0, LOG_ID_ASSERT, 4, __LINE__, csr_rd(0x20037u),
				  csr_rd(0x20041u + ps), csr_rd(0x2002au));
			return TRAIN_FAIL;
		}

		if (!mr20_bit0) {
			for (l = 0; l < NLANES; l++) {
				int start[4] = { -1, -1, -1, -1 };
				int best_l[4] = { 0, 0, 0, 0 }, best_r[4] = { -1, -1, -1, -1 };
				unsigned int k;

				uint16_t orig_aa[4];

				for (d = 0; d < 4; d++)
					orig_aa[d] = csr_rd(DB_CSR(pb, d, l, 0xaa));
				for (k = 0; k < NLANES; k++)
					csr_wr(DB_CSR(pb, 0xf, k, 0xbe), k == l ? 1u : 0u);

				for (s = 0; s <= 128; s++) {
					int pass[4] = { 0, 0, 0, 0 };

					if (s < 128) {
						csr_wr(DB_CSR(pb, 0xf, l, 0xaa), rxen_encode_aa(s));
						if (acsm_run_oneshot(ps, 200, 219, rep, shift, &polls)) {
							log_words(0, LOG_ID_ASSERT, 4, __LINE__, r, l, s);
							return TRAIN_FAIL;
						}
						for (d = 0; d < 4; d++)
							pass[d] = (csr_rd(DB_CSR(pb, d, 0, 0xbc)) & (1u << l)) == 0;
						csr_wr(DB_CSR(pb, 0xf, 0, 0xbb), 0x03ffu);
						csr_wr(DB_CSR(pb, 0xf, 0, 0xbb), 0);
					}
					for (d = 0; d < 4; d++) {
						if (pass[d] && start[d] < 0)
							start[d] = (int)s;
						if (!pass[d] && start[d] >= 0) {
							if ((int)s - start[d] > best_r[d] - best_l[d] + 1) {
								best_l[d] = start[d];
								best_r[d] = (int)s - 1;
							}
							start[d] = -1;
						}
					}
				}
				for (d = 0; d < 4; d++) {
					uint16_t orig24 = csr_rd(DB_CSR(pb, d, l, 0x24u + r));
					int found = (best_l[d] <= best_r[d]) &&
						    !(best_l[d] == 0 && best_r[d] == 127);
					unsigned int center = found
						? (unsigned int)((best_l[d] + best_r[d]) / 2)
						: 0u;
					uint16_t val = found ? rxen_encode_aa(center) : orig24;

					if (r == 0 && l == 0 && d == 0)
						log_words(0, LOG_ID_ASSERT, 5, 0x200u,
							  (uint32_t)best_l[0], (uint32_t)best_r[0],
							  orig_aa[0], orig24);
					csr_wr(DB_CSR(pb, d, l, 0xaa), found ? val : orig_aa[d]);
					if (found)
						csr_wr(DB_CSR(pb, d, l, 0x24u + r), val);
				}
			}
			csr_wr(DB_CSR(pb, 0xf, 0, 0xbe), 1);
			for (l = 1; l < NLANES; l++)
				csr_wr(DB_CSR(pb, 0xf, l, 0xbe), 0);
		} else {
			for (d = 0; d < 4; d++) {
				int start = -1, best_l = 0, best_r = -1;
				unsigned int center;

				for (s = 0; s <= 128; s++) {
					int pass = 0;

					if (s < 128) {
						csr_wr(DB_CSR(pb, d, 0, 0xaa), rxen_encode_aa(s));
						if (acsm_run_oneshot(ps, 200, 219, rep, shift, &polls))
							return TRAIN_FAIL;
						pass = (csr_rd(DB_CSR(pb, d, 0, 0xbc)) & 0x00ffu) == 0;
						csr_wr(DB_CSR(pb, 0xf, 0, 0xbb), 0x03ffu);
						csr_wr(DB_CSR(pb, 0xf, 0, 0xbb), 0);
					}
					if (pass && start < 0)
						start = (int)s;
					if (!pass && start >= 0) {
						if ((int)s - start > best_r - best_l + 1) {
							best_l = start;
							best_r = (int)s - 1;
						}
						start = -1;
					}
				}
				center = best_l <= best_r ? (unsigned int)((best_l + best_r) / 2) : 0x20u;
				csr_wr(DB_CSR(pb, d, 0, 0x20u + r), rxen_encode_aa(center));
			}
		}
	}

	{
		static const uint8_t m46 = 46, off = 0x00;

		csr_wr(DB_CSR(pb, 0xf, 0, 0xb0), 0);
		csr_wr(DB_CSR(pb, 0xf, 0, 0xb1), 0);
		csr_wr(DB_CSR(pb, 0xf, 0, 0x56), 0);
		csr_wr(0x20079u, 0);
		csr_wr(0x7f011u, (uint16_t)(csr_rd(0x70011u) & ~0x0010u));
		csr_wr(0x200a3u, 1);
		csr_wr(0x200a3u, 0);
		(void)acsm_mrw_burst(ps, shift, 3, &m46, &off, 1, &polls);
		csr_wr(DB_CSR(pb, 0xf, 0, 0x01), 0);
	}
	csr_wr(0x20041u + ps, 0);
	csr_wr(DB_CSR(pb, 0xf, 0, 0x0a), 0);
	return TRAIN_OK;
}
