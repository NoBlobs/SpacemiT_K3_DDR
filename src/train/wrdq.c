// SPDX-License-Identifier: GPL-2.0-or-later
/* Copyright (C) 2026 Thalles Campagnani */
/**
 * WrDq (``SequenceCtrl[4]``): write DQ delay and DRAM VREF (``MR14``/``MR15``)
 * training, and the non-sweeping fallback (WrLvl + ``0x20``) used when
 * ``SequenceCtrl[4] == 0``.
 *
 * Main lanes use WFF/RFF and per-lane mismatch/match counters. The
 * separate DBI sweep is not implemented.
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
/** Data lanes in the main sweep. */
#define NMAIN	8u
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
static struct eye_contour wrdq_eye[NMAIN];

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

			if (!train_present(c, (d & 2u) + r))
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
 * Arm the shared Pattern 0 write comparator for WrDq, WrDCA or DFE.
 *
 * Args:
 *     c: Training context with channel rank masks.
 *     pb: Pstate bank offset.
 *     ps: Pstate offset.
 *     ratio: DFI frequency ratio.
 */
void wrdq_arm(const struct train_ctx *c, uint32_t pb, uint8_t ps, uint8_t ratio)
{
	unsigned int x, l;

	/* Arm comparator and Pattern 0 generator */
	csr_wr(0x200f8u, 0);
	csr_wr(0x200a2u, (uint16_t)((csr_rd(0x200a2u) & 0xfffcu) | 0x0002u));
	csr_wr(0x20072u, c->cs_a);
	csr_wr(0x20073u, c->cs_b);
	csr_wr(0x2007au, 0);
	csr_wr(0x2007eu, 0);
	csr_wr(0x2006eu, 1);
	csr_wr(DB_CSR(pb, 0xf, 0, 0xb9), 0xff);
	csr_wr(DB_CSR(pb, 0xf, 0, 0xba), 1);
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
	csr_wr(0x7f060u, ratio == 4 ? 0x008cu : 0x0008u);
	csr_wr(0x3f084u, 0);
	csr_wr(DB_CSR(pb, 0xf, 0, 0x0a), 0);
	csr_wr(0x2002au, 1);
	csr_wr(0x20041u + ps, 1);

	csr_wr(DB_CSR(pb, 0xf, 0, 0x01), 0);
}

/**
 * Run one WrDq phase. The 1D sweep sets each lane centre. The subsequent
 * 2D pass reads the centres after any WrDCA retraining, sweeps DRAM VREF
 * and publishes the selected MR14 and MR15 values.
 *
 * Args:
 *     c: Training context.
 *     two_d: Zero for a 1D pass, one for 2D refinement.
 *
 * Returns:
 *     ``TRAIN_FAIL`` on an ACSM error or when a lane has no eye (and
 *     ``CsTestFail`` is updated), else ``TRAIN_OK``.
 */
enum train_status wrdq_pass(struct train_ctx *c, int two_d)
{
	static const uint8_t m46 = 46, off = 0;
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

	if (c->freq == 6400 && ratio == 4)
		rep = 0x0f;

	wrdq_arm(c, pb, ps, ratio);
	for (r = 0; r < 2; r++) {
		if (!((c->cs_a | c->cs_b) & (1u << r)))
			continue;
		if (acsm_mrw_burst(ps, shift, 1u << r, &m46, &off, 1, &polls) ||
		    acsm_load_burst_p0(ps, 1u << r))
			return TRAIN_FAIL;

		/* 1D WrDq sweep (0..211, step 2) */
		for (d = 0; !two_d && d < 4; d++) {
			struct eye_row erow[NMAIN];

			if (!train_present(c, (d & 2u) + r))
				continue;
			csr_wr(DB_CSR(pb, d, 0xf, 0xb5), 1);
			csr_wr(DB_CSR(pb, 0xf, 0, 0xbb), 0x03ffu);
			csr_wr(DB_CSR(pb, 0xf, 0, 0xbb), 0);
			for (l = 0; l < NMAIN; l++)
				eye_row_clear(&erow[l]);
			for (x = 0; x < 106; x++) {
				csr_wr(DB_CSR(pb, d, 0xf, 0x26u + r), (uint16_t)(x * 2u));
				if (acsm_run_oneshot(ps, ACSM_BURST_ENTRY, ACSM_P0_STOP, rep, shift, &polls))
					return TRAIN_FAIL;
				{
					uint16_t err = acsm_fail_mask(pb, d, NMAIN);

					for (l = 0; l < NMAIN; l++) {
						if (!(err & (1u << l)))
							eye_row_set(&erow[l], x);
					}
				}
				csr_wr(DB_CSR(pb, 0xf, 0, 0xbb), 0x03ffu);
				csr_wr(DB_CSR(pb, 0xf, 0, 0xbb), 0);
			}
			for (l = 0; l < NMAIN; l++) {
				struct eye_win w = eye_longest_run(&erow[l], 106);
				uint16_t c1d;

				if (w.left > w.right) {
					fail_mask |= 1u << ((d & 2u) + r);
					goto out;
				}
				c1d = (uint16_t)(eye_win_center(w) * 2);
				if (!l)
					csr_wr(DB_CSR(pb, d, 0, 0x28u + r), c1d);
				csr_wr(DB_CSR(pb, d, l, 0x26u + r), c1d);
			}
		}

		/* 2D WrDq sweep (DRAM VREF MR14/MR15 x TX delay) */
		if (two_d && !MB_GET(Disable2D)) {
			uint8_t vref_opt[4] = { 0 };

			for (d = 0; d < 4; d++) {
				unsigned int unit = (d & 2u) + r;
				uint8_t seed = mb_rd8(((d & 1u) ? MB_MR15_A0 : MB_MR14_A0) + unit);

				if (!train_present(c, unit))
					continue;
				uint16_t center = csr_rd(DB_CSR(pb, d, 0, 0x26u + r));
				uint16_t base_x = center >= 64u ? center - 64u : 0u;

				for (l = 0; l < NMAIN; l++)
					wrdq_eye[l].nrows = 64;

				for (v = 0; v < 64; v++) {
					static const uint8_t mr_ma[2] = { 14, 15 };
					uint8_t mr_op[2] = { (uint8_t)v, (uint8_t)v };
					struct eye_row erow[NMAIN];

					if (acsm_unit_mrw(ps, shift, unit,
							   mr_ma, mr_op, 2, &polls))
						return TRAIN_FAIL;
					for (l = 0; l < NMAIN; l++)
						eye_row_clear(&erow[l]);

					for (x = 0; x < 64; x++) {
						csr_wr(DB_CSR(pb, d, 0xf, 0x26u + r),
						       (uint16_t)(base_x + x * 2u));
						if (acsm_run_oneshot(ps, ACSM_BURST_ENTRY, ACSM_P0_STOP, rep,
								     shift, &polls))
							return TRAIN_FAIL;
						{
							uint16_t err = acsm_fail_mask(pb, d, NMAIN);

							for (l = 0; l < NMAIN; l++) {
								if (!(err & (1u << l)))
									eye_row_set(&erow[l], x);
							}
						}
						csr_wr(DB_CSR(pb, 0xf, 0, 0xbb), 0x03ffu);
						csr_wr(DB_CSR(pb, 0xf, 0, 0xbb), 0);
					}
					for (l = 0; l < NMAIN; l++) {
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

				for (l = 0; l < NMAIN; l++) {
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
							   seed, &p);
					csr_wr(DB_CSR(pb, d, l, 0x26u + r),
					       (uint16_t)(base_x + p.d));
					if (l == 0) {
						csr_wr(DB_CSR(pb, d, 0, 0x28u + r),
						       (uint16_t)(base_x + p.d));
						vref_opt[d] = p.v;
					}
					wrdq_set_margin(mrank, p.dm, p.vm);
				}
			}

			if (fail_mask)
				goto out;
			for (d = 0; d < 4; d += 2) {
				static const uint8_t ma[2] = { 14, 15 };
				unsigned int unit = d + r;

				if (!train_present(c, unit))
					continue;
				if (acsm_unit_mrw(ps, shift, unit, ma, &vref_opt[d], 2, &polls))
					return TRAIN_FAIL;
				mb_wr8(MB_MR14_A0 + unit, vref_opt[d]);
				mb_wr8(MB_MR15_A0 + unit, vref_opt[d + 1]);
			}
		}
		for (d = 0; d < 4; d += 2) {
			unsigned int unit = d + r;

			if (!train_present(c, unit))
				continue;
			mb_wr8(vref_dq_off[unit], mb_rd8(MB_MR14_A0 + unit));
			mb_wr8(vref_dqu_off[unit], mb_rd8(MB_MR15_A0 + unit));
		}
	}

out:
	csr_wr(DB_CSR(pb, 0xf, 0xf, 0xb5), 0);
	csr_wr(DB_CSR(pb, 0xf, 0, 0xb0), 0);
	csr_wr(DB_CSR(pb, 0xf, 0, 0xb1), 0);
	csr_wr(DB_CSR(pb, 0xf, 0, 0x56), 0);
	csr_wr(0x20079u, 0);
	csr_wr(0x7f011u, (uint16_t)(csr_rd(0x70011u) & ~0x0010u));
	csr_wr(DB_CSR(pb, 0xf, 0, 0x01), 0);
	csr_wr(0x20041u + ps, 0);
	csr_wr(DB_CSR(pb, 0xf, 0, 0x0a), 0);

	if (fail_mask) {
		MB_SET(CsTestFail, MB_GET(CsTestFail) | fail_mask);
		return TRAIN_FAIL;
	}
	return TRAIN_OK;
}

/**
 * Run the initial or repeated 1D write delay sweep.
 *
 * Args:
 *     c: Training context.
 *
 * Returns:
 *     TRAIN_OK on success or TRAIN_FAIL on an invalid eye or launch.
 */
enum train_status stage_wrdq(struct train_ctx *c)
{
	return wrdq_pass(c, 0);
}
