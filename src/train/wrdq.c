// SPDX-License-Identifier: GPL-2.0-or-later
/* Copyright (C) 2026 Thalles Campagnani */
/**
 * WrDq (``SequenceCtrl[4]``): write DQ delay and DRAM VREF (``MR14``/``MR15``)
 * training, and the non-sweeping fallback (WrLvl + ``0x20``) used when
 * ``SequenceCtrl[4] == 0``.
 *
 * Not yet revised against the current ``docsClean/07`` contract (compare
 * result, ``MR46``/``0x01f001`` handling, pattern MRs): see the WrDq phase of
 * ``plan.md``.
 */
/**/
#include <stdint.h>
#include "common/log.h"
#include "common/msgblk.h"
#include "hal/mmio.h"
#include "hal/timer.h"
#include "train/acsm.h"
#include "train/devinit_calc.h"
#include "train/eye.h"
#include "train/train.h"

/** Lanes per dbyte, DBI lane 8 included. */
#define NLANES	9u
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
 * 2D contours of the dbyte being swept, one per lane (in ``.bss``: too large for the stack).
 */
static struct eye_contour wrdq_eye[NLANES];

/**
 * WrDq fallback when ``SequenceCtrl[4]`` is clear: set the write delays
 * ``0x01<d>0<0x28+r>`` and ``0x01<d><l><0x26+r>`` to the WrLvl result
 * ``0x01<d>0<0x2a+r>`` plus ``0x20``, without sweeping.
 *
 * Args:
 *     c: Training context.
 */
void wrdq_fallback(struct train_ctx *c)
{
	uint32_t pb = (c->pstate & 0x80u) ? 0u : (((uint32_t)c->pstate & 1u) << 20);
	unsigned int d, r, l;

	for (d = 0; d < 4; d++) {
		for (r = 0; r < 2; r++) {
			uint16_t wd;

			if (!(c->cs_a & (1u << r)) && !(c->cs_b & (1u << r)))
				continue;
			wd = (uint16_t)(csr_rd(DB_CSR(pb, d, 0, 0x2au + r)) + 0x20u);
			csr_wr(DB_CSR(pb, d, 0, 0x28u + r), wd);
			for (l = 0; l < NLANES; l++)
				csr_wr(DB_CSR(pb, d, l, 0x26u + r), wd);
		}
	}
}

/**
 * Keep the smallest write margins of a rank in the message block
 * (``TxDqDly_Margin_*``, ``DeviceVref_Margin_*``; 0 means not yet set).
 *
 * Args:
 *     r: Rank index ``2 * channel + rank``.
 *     mh: Delay margin.
 *     mv: Voltage margin.
 */
static void wrdq_set_margin(unsigned int r, uint8_t mh, uint8_t mv)
{
	static const uint16_t tx_off[4] = {
		MB_TxDqDly_Margin_A0, MB_TxDqDly_Margin_A1,
		MB_TxDqDly_Margin_B0, MB_TxDqDly_Margin_B1,
	};
	static const uint16_t dv_off[4] = {
		MB_DeviceVref_Margin_A0, MB_DeviceVref_Margin_A1,
		MB_DeviceVref_Margin_B0, MB_DeviceVref_Margin_B1,
	};
	uint8_t cur_h = mb_rd8(tx_off[r]), cur_v = mb_rd8(dv_off[r]);

	if (!cur_h || mh < cur_h)
		mb_wr8(tx_off[r], mh);
	if (!cur_v || mv < cur_v)
		mb_wr8(dv_off[r], mv);
}

/**
 * Run WrDq: arm the comparator and the ``Pattern = 0`` generator, then per
 * rank a 1D sweep of ``0x01<d>f<0x26+r>`` (0-211, step 2) and, unless
 * ``Disable2D``, a 2D sweep of the DRAM VREF (``MR14``/``MR15``, 64 steps) by
 * 64 delays around the 1D centre; commit the per-lane delays, the DRAM VREF,
 * ``TrainedVREFDQ*`` and the margins.
 *
 * Args:
 *     c: Training context.
 *
 * Returns:
 *     ``TRAIN_FAIL`` on an ACSM error or when a lane has no 2D eye (and
 *     ``CsTestFail`` is updated), else ``TRAIN_OK``.
 */
enum train_status stage_wrdq(struct train_ctx *c)
{
	static const uint8_t pat_ma[4] = { 33, 34, 31, 32 };
	static const uint8_t pat_op[4] = { 0x3c, 0x5a, 0x00, 0x00 };
	static const uint8_t m46 = 46, on = 0x04, off = 0x00;
	static const uint16_t vref_dq_off[4] = {
		MB_TrainedVREFDQ_A0, MB_TrainedVREFDQ_A1,
		MB_TrainedVREFDQ_B0, MB_TrainedVREFDQ_B1,
	};
	static const uint16_t vref_dqu_off[4] = {
		MB_TrainedVREFDQU_A0, MB_TrainedVREFDQU_A1,
		MB_TrainedVREFDQU_B0, MB_TrainedVREFDQU_B1,
	};
	uint32_t pb = (c->pstate & 0x80u) ? 0u : (((uint32_t)c->pstate & 1u) << 20);
	uint8_t ps = c->pstate & 0x0fu;
	uint8_t shift = delay_shift(csr_rd(0xc0080u));
	uint8_t ratio = MB_GET(DfiFreqRatio);
	uint16_t rep = acsm_repeat_20027(MB_GET(MsgMisc), MB_GET(BitTimeControl), 1);
	uint16_t t2d = MB_GET(Train2DMisc);
	uint8_t wd = MB_GET(TX2D_Delay_Weight), wv = MB_GET(TX2D_Voltage_Weight);
	unsigned int r, d, l, x, v;
	uint32_t polls = 0;
	uint8_t fail_mask = 0;
	uint16_t center1d[4][2][NLANES];

	/* Arm comparator and Pattern 0 generator */
	csr_wr(0x200f8u, 0);
	csr_wr(0x200a2u, (uint16_t)((csr_rd(0x200a2u) & 0xfffcu) | 0x0002u));
	csr_wr(0x20072u, c->cs_a);
	csr_wr(0x20073u, c->cs_b);
	csr_wr(0x2007au, 0);
	csr_wr(0x2007eu, 0);
	csr_wr(0x2006eu, 0);
	csr_wr(DB_CSR(pb, 0xf, 0, 0x56), 1);
	csr_wr(DB_CSR(pb, 0xf, 0, 0xa7), 0);
	csr_wr(0x200c0u, 0);
	csr_wr(0x200c1u, 0);
	csr_wr(0x20079u, 0x0040u);
	csr_wr(DB_CSR(pb, 0xf, 0, 0xb3), 1);
	csr_wr(DB_CSR(pb, 0xf, 0, 0xb4), 1);
	csr_wr(DB_CSR(pb, 0xf, 0, 0xb1), 1);
	csr_wr(DB_CSR(pb, 0xf, 0, 0xb0), ratio == 4 ? 0x34u : 0x30u);
	for (x = 0x61; x <= 0x64; x++)
		csr_wr(0x7f000u | x, 0xffffu);
	for (l = 0; l < NLANES; l++)
		for (x = 0x24; x <= 0x2b; x++)
			csr_wr(0x70000u | (l << 8) | x, 0x5a3cu);
	csr_wr(0x7f065u, 0);
	csr_wr(0x7f0d6u, 0x0100u);
	csr_wr(0x7f0d7u, 0x0100u);
	csr_wr(0x7f011u, 0x0016u);
	csr_wr(0x7f060u, ratio == 4 ? 0x0088u : 0x0008u);
	csr_wr(0x3f084u, 0);
	csr_wr(DB_CSR(pb, 0xf, 0, 0x0a), 0);
	csr_wr(0x2002au, 1);
	csr_wr(0x20041u + ps, 1);

	if (acsm_mrw_burst(ps, shift, 3, pat_ma, pat_op, 4, &polls))
		return TRAIN_FAIL;
	csr_wr(DB_CSR(pb, 0xf, 0, 0x01), 1);
	if (acsm_mrw_burst(ps, shift, 3, &m46, &on, 1, &polls))
		return TRAIN_FAIL;

	for (r = 0; r < 2; r++) {
		uint8_t mr14 = mb_rd8(MB_MR14_A0 + r);
		uint8_t mr15 = mb_rd8(MB_MR15_A0 + r);

		if (!(c->cs_a & (1u << r)) && !(c->cs_b & (1u << r)))
			continue;
		if (acsm_load_burst_p0(ps, 1u << r))
			return TRAIN_FAIL;

		/* 1D WrDq sweep (0..211, step 2) */
		for (d = 0; d < 4; d++) {
			struct eye_row erow[NLANES];

			for (l = 0; l < NLANES; l++)
				eye_row_clear(&erow[l]);
			for (x = 0; x < 106; x++) {
				csr_wr(DB_CSR(pb, d, 0xf, 0x26u + r), (uint16_t)(x * 2u));
				if (acsm_run_oneshot(ps, 200, 219, rep, shift, &polls))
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
				struct eye_win w = eye_longest_run(&erow[l], 106);
				uint16_t c1d = (w.left <= w.right)
					? (uint16_t)(eye_win_center(w) * 2)
					: (uint16_t)(csr_rd(DB_CSR(pb, d, 0, 0x2au + r)) + 0x20u);

				center1d[d][r][l] = c1d;
				csr_wr(DB_CSR(pb, d, l, 0x26u + r), c1d);
			}
			csr_wr(DB_CSR(pb, d, 0, 0x28u + r), center1d[d][r][0]);
		}

		/* 2D WrDq sweep (DRAM VREF MR14/MR15 x TX delay) */
		if (!MB_GET(Disable2D)) {
			uint8_t vref_opt[4] = { mr14, mr14, mr14, mr14 };

			for (d = 0; d < 4; d++) {
				uint16_t base_x = center1d[d][r][0] >= 64u
					? (uint16_t)(center1d[d][r][0] - 64u) : 0u;

				for (l = 0; l < NLANES; l++)
					wrdq_eye[l].nrows = 64;

				for (v = 0; v < 64; v++) {
					static const uint8_t mr_ma[2] = { 14, 15 };
					uint8_t mr_op[2] = { (uint8_t)v, (uint8_t)v };
					struct eye_row erow[NLANES];

					if (acsm_mrw_burst(ps, shift, 1u << r,
							   mr_ma, mr_op, 2, &polls))
						return TRAIN_FAIL;
					for (l = 0; l < NLANES; l++)
						eye_row_clear(&erow[l]);

					for (x = 0; x < 64; x++) {
						csr_wr(DB_CSR(pb, d, 0xf, 0x26u + r),
						       (uint16_t)(base_x + x * 2u));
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
						wrdq_eye[l].row[v] = w;
					}
				}

				for (l = 0; l < NLANES; l++) {
					struct eye_pick p = eye_contour_pick(&wrdq_eye[l],
									     t2d, wd, wv);
					unsigned int mrank = (d < 2) ? r : (2u + r);

					if (!p.found) {
						fail_mask |= (uint8_t)(1u << mrank);
						continue;
					}
					if (r == 0 && d == 0 && l == 0)
						log_words(0, LOG_ID_ASSERT, 5, 0x400u,
							  (uint32_t)(base_x + p.d), p.v,
							  p.dm, p.vm);
					eye_stream_contour(ps, (uint8_t)r, (uint8_t)d,
							   (uint8_t)l, &wrdq_eye[l],
							   mr14, &p);
					csr_wr(DB_CSR(pb, d, l, 0x26u + r),
					       (uint16_t)(base_x + p.d));
					if (l == 0) {
						csr_wr(DB_CSR(pb, d, 0, 0x28u + r),
						       (uint16_t)(base_x + p.d));
						vref_opt[mrank] = p.v;
					}
					wrdq_set_margin(mrank, p.dm, p.vm);
				}
			}

			/* Program optimal DRAM VREF and record in Message Block */
			{
				static const uint8_t mr_ma[2] = { 14, 15 };
				uint8_t ch_a_v = vref_opt[r];
				uint8_t ch_b_v = vref_opt[2u + r];
				uint8_t mr_op[2] = { ch_a_v, ch_a_v };

				if (acsm_mrw_burst(ps, shift, 1u << r, mr_ma, mr_op, 2, &polls))
					return TRAIN_FAIL;
				mb_wr8(MB_MR14_A0 + r, ch_a_v);
				mb_wr8(MB_MR15_A0 + r, ch_a_v);
				mb_wr8(vref_dq_off[r], ch_a_v);
				mb_wr8(vref_dqu_off[r], ch_a_v);

				if (c->cs_b & (1u << r)) {
					mb_wr8(MB_MR14_B0 + r, ch_b_v);
					mb_wr8(MB_MR15_B0 + r, ch_b_v);
					mb_wr8(vref_dq_off[2u + r], ch_b_v);
					mb_wr8(vref_dqu_off[2u + r], ch_b_v);
				}
			}
		} else {
			mb_wr8(vref_dq_off[r], mr14);
			mb_wr8(vref_dqu_off[r], mr15);
			if (c->cs_b & (1u << r)) {
				mb_wr8(vref_dq_off[2u + r], mb_rd8(MB_MR14_B0 + r));
				mb_wr8(vref_dqu_off[2u + r], mb_rd8(MB_MR15_B0 + r));
			}
		}
	}

	csr_wr(DB_CSR(pb, 0xf, 0, 0xb0), 0);
	csr_wr(DB_CSR(pb, 0xf, 0, 0xb1), 0);
	csr_wr(DB_CSR(pb, 0xf, 0, 0x56), 0);
	csr_wr(0x20079u, 0);
	csr_wr(0x7f011u, (uint16_t)(csr_rd(0x70011u) & ~0x0010u));
	if (acsm_mrw_burst(ps, shift, 3, &m46, &off, 1, &polls))
		return TRAIN_FAIL;
	csr_wr(DB_CSR(pb, 0xf, 0, 0x01), 0);
	csr_wr(0x20041u + ps, 0);
	csr_wr(DB_CSR(pb, 0xf, 0, 0x0a), 0);

	if (fail_mask) {
		MB_SET(CsTestFail, MB_GET(CsTestFail) | fail_mask);
		return TRAIN_FAIL;
	}
	return TRAIN_OK;
}
