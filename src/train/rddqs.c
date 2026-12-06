// SPDX-License-Identifier: GPL-2.0-or-later
/* Copyright (C) 2026 Thalles Campagnani */
/*
 * RdDQS (SequenceCtrl[3]) — 1D (Pattern 4/7) and 2D (Pattern 0) read DQS
 * delay & RX VREF eye training (docsClean/07).
 */
#include <stdint.h>
#include "common/log.h"
#include "common/msgblk.h"
#include "hal/mmio.h"
#include "hal/timer.h"
#include "train/acsm.h"
#include "train/devinit_calc.h"
#include "train/eye.h"
#include "train/train.h"

#define NLANES	9u
#define DB_CSR(pb, d, l, xx) \
	(0x10000u | (pb) | ((uint32_t)(d) << 12) | ((uint32_t)(l) << 8) | (xx))

/* Kept in .bss (~2.3 KiB) to stay well off the ARC stack. */
static struct eye_contour rddqs_eye[NLANES];

static void pulse_2f0a0(uint8_t shift)
{
	uint32_t ticks = delay_scaled(0x20u, shift);

	csr_wr(0x2f0a0u, 1);
	if (ticks < 16u)
		(void)csr_rd(0x20024u);
	else
		timer_delay_ticks(ticks);
	csr_wr(0x2f0a0u, 0);
}

static void rddqs_arm(uint32_t pb, uint8_t ps, uint8_t ratio,
		      uint8_t cs_a, uint8_t cs_b, uint16_t g7_11, uint16_t g7_60)
{
	unsigned int d, l, off;

	csr_wr(0x200f8u, 0);
	csr_wr(0x200a2u, (uint16_t)((csr_rd(0x200a2u) & 0xfffcu) | 0x0002u));
	csr_wr(0x20090u, 1);
	for (d = 0; d < 4; d++) {
		for (l = 0; l < 8; l++)
			csr_wr(DB_CSR(pb, d, l, 0x80), 0);
		csr_wr(DB_CSR(pb, d, 0, 0xbe), 1);
		for (l = 1; l < NLANES; l++)
			csr_wr(DB_CSR(pb, d, l, 0xbe), 0);
	}
	csr_wr(0x20028u, 1);
	csr_wr(0x2f0a5u, 1);
	csr_wr(0x2f077u, 0);

	csr_wr(0x20072u, cs_a);
	csr_wr(0x20073u, cs_b);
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

	for (off = 0x61; off <= 0x64; off++)
		csr_wr(0x7f000u | off, 0xffffu);
	for (l = 0; l < NLANES; l++)
		for (off = 0x24; off <= 0x2b; off++)
			csr_wr(0x70000u | (l << 8) | off, 0x5a3cu);
	log_words(0, LOG_ID_ASSERT, 4, 0x315u, csr_rd(0x70065u),
		  csr_rd(0x70024u), csr_rd(0x70124u));
	csr_wr(0x7f065u, 0);
	csr_wr(0x7f0d6u, 0x0100u);
	csr_wr(0x7f0d7u, 0x0100u);
	csr_wr(0x7f011u, g7_11);
	csr_wr(0x7f060u, g7_60);

	csr_wr(0x3f084u, 0);
	csr_wr(DB_CSR(pb, 0xf, 0, 0x0a), 0);
	csr_wr(0x2002au, 1);
	csr_wr(0x20041u + ps, 1);
	csr_wr(0x20028u, 1);
	csr_wr(0x2f0a5u, 1);
	csr_wr(0x2f077u, 0);
}

static void rddqs_set_margin(unsigned int r, uint8_t mh, uint8_t mv)
{
	static const uint16_t rx_off[4] = {
		MB_RxClkDly_Margin_A0, MB_RxClkDly_Margin_A1,
		MB_RxClkDly_Margin_B0, MB_RxClkDly_Margin_B1,
	};
	static const uint16_t vr_off[4] = {
		MB_VrefDac_Margin_A0, MB_VrefDac_Margin_A1,
		MB_VrefDac_Margin_B0, MB_VrefDac_Margin_B1,
	};
	uint8_t cur_h = mb_rd8(rx_off[r]), cur_v = mb_rd8(vr_off[r]);

	if (!cur_h || mh < cur_h)
		mb_wr8(rx_off[r], mh);
	if (!cur_v || mv < cur_v)
		mb_wr8(vr_off[r], mv);
}

static int rddqs_1d(struct train_ctx *c, uint32_t pb, uint8_t ps,
		    uint8_t shift, uint16_t rep)
{
	unsigned int r, d, l, pass, x;
	uint32_t polls = 0;

	for (r = 0; r < 2; r++) {
		if (!(c->cs_a & (1u << r)) && !(c->cs_b & (1u << r)))
			continue;
		if (acsm_load_burst_p0(ps, 1u << r))
			return -1;
		for (d = 0; d < 4; d++)
			csr_wr(DB_CSR(pb, d, 0xf, 0xb5), (8u << 10) | 0x4001u);

		if (r == 0) {
			static const uint8_t ma33_34[2] = { 33, 34 };
			static const uint8_t z_op[2] = { 0x00, 0x00 };
			static const uint8_t f_op[2] = { 0xff, 0xff };
			uint16_t bc_zero, bc_ones, b7_zero, b7_ones;
			unsigned int l2, off2;

			csr_wr(DB_CSR(pb, 0xf, 0, 0xb9u), 0);
			csr_wr(DB_CSR(pb, 0xf, 0, 0xbau), 0);
			csr_wr(DB_CSR(pb, 0, 0, 0x0cu), 0x98u);
			csr_wr(DB_CSR(pb, 0, 0xf, 0x26u), 0xc0u);
			csr_wr(DB_CSR(pb, 0, 0xf, 0x4eu), 0x38u);
			csr_wr(DB_CSR(pb, 0, 0xf, 0x4fu), 0x38u);
			csr_wr(DB_CSR(pb, 0, 0xf, 0xaau), 0x0800u);

			/* Test 1: all-zero pattern (0x0000) */
			for (l2 = 0; l2 < NLANES; l2++)
				for (off2 = 0x24; off2 <= 0x2b; off2++)
					csr_wr(0x70000u | (l2 << 8) | off2, 0x0000u);
			csr_wr(0x7f065u, 0);
			acsm_mrw_burst(ps, shift, 3, ma33_34, z_op, 2, &polls);
			csr_wr(DB_CSR(pb, 0xf, 0, 0xbb), 0x03ffu);
			csr_wr(DB_CSR(pb, 0xf, 0, 0xbb), 0);
			acsm_run_oneshot(ps, 200, 219, 0, shift, &polls);
			bc_zero = csr_rd(DB_CSR(pb, 0, 0, 0xbc));
			b7_zero = csr_rd(DB_CSR(pb, 0, 0, 0xb7));

			/* Test 2: all-ones pattern (0xffff) */
			for (l2 = 0; l2 < NLANES; l2++)
				for (off2 = 0x24; off2 <= 0x2b; off2++)
					csr_wr(0x70000u | (l2 << 8) | off2, 0xffffu);
			csr_wr(0x7f065u, 0);
			acsm_mrw_burst(ps, shift, 3, ma33_34, f_op, 2, &polls);
			csr_wr(DB_CSR(pb, 0xf, 0, 0xbb), 0x03ffu);
			csr_wr(DB_CSR(pb, 0xf, 0, 0xbb), 0);
			acsm_run_oneshot(ps, 200, 219, 0, shift, &polls);
			bc_ones = csr_rd(DB_CSR(pb, 0, 0, 0xbc));
			b7_ones = csr_rd(DB_CSR(pb, 0, 0, 0xb7));

			log_words(0, LOG_ID_ASSERT, 5, 0x335u,
				  bc_zero, b7_zero, bc_ones, b7_ones);
			return -1;
		}

		for (pass = 0; pass < 2; pass++) {
			uint8_t reg = pass ? 0x4fu : 0x4eu;

			for (d = 0; d < 4; d++) {
				struct eye_row rows[NLANES];

				for (l = 0; l < NLANES; l++)
					eye_row_clear(&rows[l]);
				for (x = 0; x < 64; x++) {
					uint16_t tap = (uint16_t)(x * 2u);

					csr_wr(DB_CSR(pb, d, 0xf, reg), tap);
					if (acsm_run_oneshot(ps, 200, 219, rep, shift, &polls))
						return -1;
					if (r == 0 && pass == 0 && d == 0 && x == 0)
						log_words(0, LOG_ID_ASSERT, 5, 0x310u, polls,
							  csr_rd(0x70065u), csr_rd(0x70060u),
							  csr_rd(0x70011u));
					{
						uint16_t err = csr_rd(DB_CSR(pb, d, 0, 0xbc));

						for (l = 0; l < NLANES; l++) {
							if (!(err & (1u << l)))
								eye_row_set(&rows[l], x);
						}
					}
					csr_wr(DB_CSR(pb, 0xf, 0, 0xbb), 0x03ffu);
					csr_wr(DB_CSR(pb, 0xf, 0, 0xbb), 0);
				}
				for (l = 0; l < NLANES; l++) {
					struct eye_win w = eye_longest_run(&rows[l], 64);

					if (w.left <= w.right) {
						uint16_t mid = (uint16_t)(eye_win_center(w) * 2);
						uint16_t seed = csr_rd(DB_CSR(pb, d, l, pass ? 0x51u : 0x50u));

						csr_wr(DB_CSR(pb, d, l, reg),
						       (uint16_t)((mid + seed) >> 1));
					}
				}
			}
		}
	}
	return 0;
}

enum train_status stage_rddqs(struct train_ctx *c)
{
	static const uint8_t pat_ma[4] = { 33, 34, 31, 32 };
	static const uint8_t pat_op[4] = { 0x3c, 0x5a, 0x00, 0x00 };
	static const uint8_t m46 = 46, on = 0x04, off = 0x00;
	uint32_t pb = (c->pstate & 0x80u) ? 0u : (((uint32_t)c->pstate & 1u) << 20);
	uint8_t ps = c->pstate & 0x0fu;
	uint8_t shift = delay_shift(csr_rd(0xc0080u));
	uint8_t ratio = MB_GET(DfiFreqRatio);
	uint16_t rep = acsm_repeat_20027(MB_GET(MsgMisc), MB_GET(BitTimeControl), 1);
	uint16_t t2d = MB_GET(Train2DMisc);
	uint8_t wd = MB_GET(RX2D_Delay_Weight), wv = MB_GET(RX2D_Voltage_Weight);
	uint16_t seed50[4][NLANES], seed51[4][NLANES];
	unsigned int d, l, r, pass, v, x;
	uint32_t polls = 0;
	uint8_t fail_mask = 0;

	for (d = 0; d < 4; d++) {
		for (l = 0; l < NLANES; l++) {
			seed50[d][l] = csr_rd(DB_CSR(pb, d, l, 0x50));
			seed51[d][l] = csr_rd(DB_CSR(pb, d, l, 0x51));
		}
	}

	rddqs_arm(pb, ps, ratio, c->cs_a, c->cs_b, 0x0016u,
		  ratio == 4 ? 0x0088u : 0x0008u);
	pulse_2f0a0(shift);
	if (acsm_mrw_burst(ps, shift, 3, pat_ma, pat_op, 4, &polls))
		return TRAIN_FAIL;
	csr_wr(DB_CSR(pb, 0xf, 0, 0x01), 1);
	if (acsm_mrw_burst(ps, shift, 3, &m46, &on, 1, &polls))
		return TRAIN_FAIL;
	pulse_2f0a0(shift);

	/* 1D pass */
	if (rddqs_1d(c, pb, ps, shift, rep))
		return TRAIN_FAIL;

	/* 2D passes (even 0x4e then odd 0x4f) */
	if (!MB_GET(Disable2D)) {
		for (r = 0; r < 2; r++) {
			if (!(c->cs_a & (1u << r)) && !(c->cs_b & (1u << r)))
				continue;
			if (acsm_load_burst_p0(ps, 1u << r))
				return TRAIN_FAIL;

			for (pass = 0; pass < 2; pass++) {
				uint8_t reg = pass ? 0x4fu : 0x4eu;

				if (pass == 0) {
					csr_wr(0x7f011u, 0x0016u);
					csr_wr(0x7f060u, ratio == 4 ? 0x0088u : 0x0008u);
				} else {
					csr_wr(0x7f011u, 0x0010u);
					csr_wr(0x7f060u, ratio == 4 ? 0x008cu : 0x000cu);
				}

				for (d = 0; d < 4; d++) {
					uint16_t vref_seed = csr_rd(DB_CSR(pb, d, 0, 0x10u + r));

					for (l = 0; l < NLANES; l++)
						rddqs_eye[l].nrows = 64;

					for (v = 0; v < 64; v++) {
						struct eye_row erow[NLANES];
						uint16_t v4 = (uint16_t)(v >> 2);

						csr_wr(DB_CSR(pb, d, 0xf, 0xb5),
						       (uint16_t)((v4 << 10) | 0x4001u));
						for (l = 0; l < NLANES; l++)
							eye_row_clear(&erow[l]);

						for (x = 0; x < 64; x++) {
							csr_wr(DB_CSR(pb, d, 0xf, reg),
							       (uint16_t)(x * 2u));
							if (acsm_run_oneshot(ps, 200, 219, rep,
									     shift, &polls))
								return TRAIN_FAIL;
							{
								uint16_t err = csr_rd(DB_CSR(pb, d, 0, 0xbc));

								for (l = 0; l < NLANES; l++) {
									if (!(err & (1u << l)))
										eye_row_set(&erow[l], x);
								}
							}
							csr_wr(DB_CSR(pb, 0xf, 0, 0xbb), 0x03ffu);
							csr_wr(DB_CSR(pb, 0xf, 0, 0xbb), 0);
						}
						for (l = 0; l < NLANES; l++) {
							struct eye_win w = eye_contour_row(&erow[l], 64);

							if (w.left <= w.right) {
								w.left = (int16_t)(w.left * 2);
								w.right = (int16_t)(w.right * 2 + 1);
								if (w.right > 127)
									w.right = 127;
							}
							rddqs_eye[l].row[v] = w;
						}
					}

					for (l = 0; l < NLANES; l++) {
						struct eye_pick p = eye_contour_pick(&rddqs_eye[l],
										     t2d, wd, wv);
						unsigned int mrank = (d < 2) ? r : (2u + r);

						if (!p.found) {
							fail_mask |= (uint8_t)(1u << mrank);
							continue;
						}
						if (r == 0 && d == 0 && l == 0)
							log_words(0, LOG_ID_ASSERT, 5,
								  0x300u + pass, p.d, p.v,
								  p.dm, p.vm);
						eye_stream_contour(ps, (uint8_t)r, (uint8_t)d,
								   (uint8_t)l, &rddqs_eye[l],
								   vref_seed, &p);
						csr_wr(DB_CSR(pb, d, l, reg), p.d);
						if (pass == 1) {
							uint16_t pv = eye_pack_rx_vref((int)vref_seed,
										       (int)p.v);
							csr_wr(DB_CSR(pb, d, l, 0x10u + r), pv);
							csr_wr(DB_CSR(pb, d, l, 0x12u + r), pv);
							rddqs_set_margin(mrank, p.dm, p.vm);
						}
					}
				}
			}
		}
	}

	/* Exit sequence (docsClean/07) */
	csr_wr(DB_CSR(pb, 0xf, 0, 0xb0), 0);
	csr_wr(DB_CSR(pb, 0xf, 0, 0xb1), 0);
	csr_wr(DB_CSR(pb, 0xf, 0, 0x56), 0);
	csr_wr(0x200c0u, 0);
	csr_wr(0x200c1u, 0);
	csr_wr(0x20079u, 0);
	csr_wr(0x7f011u, (uint16_t)(csr_rd(0x70011u) & ~0x0010u));
	csr_wr(0x200a3u, 1);
	csr_wr(0x200a3u, 0);
	if (acsm_mrw_burst(ps, shift, 3, &m46, &off, 1, &polls))
		return TRAIN_FAIL;
	csr_wr(DB_CSR(pb, 0xf, 0, 0x01), 0);
	csr_wr(0x20041u + ps, 0);
	csr_wr(DB_CSR(pb, 0xf, 0, 0x0a), 0);
	pulse_2f0a0(shift);

	if (!(MB_GET(DisableTrainingLoop) & 2u)) {
		for (d = 0; d < 4; d++) {
			for (l = 0; l < NLANES; l++) {
				csr_wr(DB_CSR(pb, d, l, 0x50), seed50[d][l]);
				csr_wr(DB_CSR(pb, d, l, 0x51), seed51[d][l]);
			}
		}
	}

	if (fail_mask) {
		MB_SET(CsTestFail, MB_GET(CsTestFail) | fail_mask);
		return TRAIN_FAIL;
	}
	return TRAIN_OK;
}
