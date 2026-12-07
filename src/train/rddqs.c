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

/* RX VREF DAC + comparator arm: bit 0 arms b7; bit 14 is not set on K3 */
#define RDDQS_B5(v4)	((uint16_t)(((v4) << 10) | 0x0001u))
/* Lanes 0..7 use the main sweep; lane 8 (DBI) needs the MR46 = 0x04 pass */
#define NMAIN	8u

static void sticky_clear_init(uint32_t pb)
{
	static const uint16_t seq[5] = { 0x0000, 0x01ff, 0x03ff, 0x01ff, 0x0000 };
	unsigned int i;

	for (i = 0; i < 5; i++)
		csr_wr(DB_CSR(pb, 0xf, 0, 0xbb), seq[i]);
}

static void sticky_clear(uint32_t pb)
{
	csr_wr(DB_CSR(pb, 0xf, 0, 0xbb), 0x03ffu);
	csr_wr(DB_CSR(pb, 0xf, 0, 0xbb), 0);
}

/* Bit l set when lane l of dbyte d failed the last burst (b7 != 0). */
static uint16_t b7_fail_mask(uint32_t pb, unsigned int d, unsigned int nl)
{
	uint16_t m = 0;
	unsigned int l;

	for (l = 0; l < nl; l++)
		if (csr_rd(DB_CSR(pb, d, l, 0xb7)))
			m |= (uint16_t)(1u << l);
	return m;
}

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

	/*
	 * Comparator arming (docsClean 2cff13d): feedback capture off for
	 * RdDQS, b5 bit 0 arms b7 (bit 14 stays clear on K3 LPDDR5), then the
	 * 5-write initial sticky clear.
	 */
	csr_wr(DB_CSR(pb, 0xf, 0, 0xb9), 0);
	csr_wr(DB_CSR(pb, 0xf, 0, 0xba), 0);
	for (d = 0; d < 4; d++)
		csr_wr(DB_CSR(pb, d, 0xf, 0xb5), RDDQS_B5(8u));
	sticky_clear_init(pb);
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

/*
 * Experiment 024 (temporary): find the register that reports a failing read.
 * Snapshot groups 0x01 (dbyte 0, lanes 0..8), 0x07 (lanes 0..8) and 0x02
 * (0x000..0x3ff) right after one entry-200 burst with the trained read
 * delays, take a second good snapshot to mark registers that change on
 * their own, then compare against bursts with 0x4e/0x4f = 0 and = 126 on all
 * dbytes. Each stable register that differs is streamed as 0x341.
 */
#define CD_N1	(9u * 256u)
#define CD_N	(CD_N1 * 2u + 0x400u)
static uint16_t cd_snap[CD_N];
static uint8_t cd_noisy[CD_N / 8u];

static uint32_t cd_index(uint32_t pb, unsigned int i)
{
	if (i < CD_N1)
		return DB_CSR(pb, 0, i >> 8, i & 0xffu);
	if (i < 2u * CD_N1)
		return 0x70000u | (i - CD_N1);
	return 0x20000u | (i - 2u * CD_N1);
}

static int cd_burst(uint32_t pb, uint8_t ps, uint8_t shift, uint16_t rep, uint16_t tap)
{
	uint32_t polls = 0;
	unsigned int d, l;

	if (tap != 0xffffu)
		for (d = 0; d < 4; d++) {
			csr_wr(DB_CSR(pb, d, 0xf, 0x4e), tap);
			csr_wr(DB_CSR(pb, d, 0xf, 0x4f), tap);
		}
	(void)l;
	return acsm_run_oneshot(ps, 200, 219, rep, shift, &polls);
}

static void csrdiff_probe(uint32_t pb, uint8_t ps, uint8_t shift, uint16_t rep)
{
	static uint16_t s4e[4][NLANES], s4f[4][NLANES];
	static const uint16_t taps[2] = { 0, 126 };
	unsigned int i, d, l, t, nnoisy = 0, ndiff;

	for (d = 0; d < 4; d++)
		for (l = 0; l < NLANES; l++) {
			s4e[d][l] = csr_rd(DB_CSR(pb, d, l, 0x4e));
			s4f[d][l] = csr_rd(DB_CSR(pb, d, l, 0x4f));
		}
	log_words(0, LOG_ID_ASSERT, 3, 0x342u, 0, CD_N);
	sticky_clear(pb);
	cd_burst(pb, ps, shift, rep, 0xffffu);
	for (i = 0; i < CD_N; i++)
		cd_snap[i] = csr_rd(cd_index(pb, i));
	log_words(0, LOG_ID_ASSERT, 3, 0x342u, 1, 0);
	sticky_clear(pb);
	cd_burst(pb, ps, shift, rep, 0xffffu);
	for (i = 0; i < CD_N; i++) {
		if (csr_rd(cd_index(pb, i)) != cd_snap[i]) {
			cd_noisy[i >> 3] |= (uint8_t)(1u << (i & 7u));
			nnoisy++;
		}
	}
	log_words(0, LOG_ID_ASSERT, 3, 0x342u, 2, nnoisy);
	for (t = 0; t < 2; t++) {
		sticky_clear(pb);
		cd_burst(pb, ps, shift, rep, taps[t]);
		ndiff = 0;
		for (i = 0; i < CD_N; i++) {
			uint32_t idx = cd_index(pb, i);
			uint16_t v;

			if (cd_noisy[i >> 3] & (1u << (i & 7u)))
				continue;
			v = csr_rd(idx);
			if (v != cd_snap[i]) {
				if (ndiff < 120u)
					log_words(0, LOG_ID_ASSERT, 5, 0x341u, taps[t],
						  idx, cd_snap[i], v);
				ndiff++;
			}
		}
		log_words(0, LOG_ID_ASSERT, 4, 0x342u, 3u + t, taps[t], ndiff);
		for (d = 0; d < 4; d++)
			for (l = 0; l < NLANES; l++) {
				csr_wr(DB_CSR(pb, d, l, 0x4e), s4e[d][l]);
				csr_wr(DB_CSR(pb, d, l, 0x4f), s4f[d][l]);
			}
	}
	/* noisy list, for reference */
	for (i = 0, t = 0; i < CD_N && t < 60u; i++)
		if (cd_noisy[i >> 3] & (1u << (i & 7u))) {
			log_words(0, LOG_ID_ASSERT, 3, 0x343u, cd_index(pb, i), cd_snap[i]);
			t++;
		}
	sticky_clear(pb);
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
			csr_wr(DB_CSR(pb, d, 0xf, 0xb5), RDDQS_B5(8u));

		/* Experiment 024 (temporary): CSR snapshot diff, then stop. */
		if (r == 0) {
			csrdiff_probe(pb, ps, shift, rep);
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
					{
						uint16_t err = b7_fail_mask(pb, d, NMAIN);

						for (l = 0; l < NMAIN; l++) {
							if (!(err & (1u << l)))
								eye_row_set(&rows[l], x);
						}
					}
					sticky_clear(pb);
				}
				for (l = 0; l < NMAIN; l++) {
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
	/*
	 * Pattern = 0 writes the pattern into the DRAM write FIFO and reads it
	 * back: no MR31..MR34 writes. The main 8-lane sweep keeps 0x01f001 = 0
	 * and MR46 = 0 (docsClean 2cff13d); lane 8 (DBI) is not trained here.
	 */
	csr_wr(DB_CSR(pb, 0xf, 0, 0x01), 0);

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
						       RDDQS_B5(v4));
						for (l = 0; l < NLANES; l++)
							eye_row_clear(&erow[l]);

						for (x = 0; x < 64; x++) {
							csr_wr(DB_CSR(pb, d, 0xf, reg),
							       (uint16_t)(x * 2u));
							if (acsm_run_oneshot(ps, 200, 219, rep,
									     shift, &polls))
								return TRAIN_FAIL;
							{
								uint16_t err = b7_fail_mask(pb, d, NMAIN);

								for (l = 0; l < NMAIN; l++) {
									if (!(err & (1u << l)))
										eye_row_set(&erow[l], x);
								}
							}
							sticky_clear(pb);
						}
						for (l = 0; l < NMAIN; l++) {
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

					for (l = 0; l < NMAIN; l++) {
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

	/* Exit sequence (docsClean/07); MR46 stays 0 (no DBI pass ran) */
	csr_wr(DB_CSR(pb, 0xf, 0xf, 0xb5), 0);
	csr_wr(DB_CSR(pb, 0xf, 0, 0xb0), 0);
	csr_wr(DB_CSR(pb, 0xf, 0, 0xb1), 0);
	csr_wr(DB_CSR(pb, 0xf, 0, 0x56), 0);
	csr_wr(0x200c0u, 0);
	csr_wr(0x200c1u, 0);
	csr_wr(0x20079u, 0);
	csr_wr(0x7f011u, (uint16_t)(csr_rd(0x70011u) & ~0x0010u));
	csr_wr(0x200a3u, 1);
	csr_wr(0x200a3u, 0);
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
