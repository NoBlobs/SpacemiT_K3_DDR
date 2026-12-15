// SPDX-License-Identifier: GPL-2.0-or-later
/* Copyright (C) 2026 Thalles Campagnani */
/*
 * LPCA (SequenceCtrl[12]) — CA/CS group 0x03 setup & MR12 VREF-CA
 * propagation (docsClean/07).
 */
#include <stdint.h>
#include "common/msgblk.h"
#include "common/log.h"
#include "hal/mmio.h"
#include "hal/timer.h"
#include "train/acsm.h"
#include "train/devinit_calc.h"
#include "train/train.h"

#define DB_CSR(pb, d, l, xx) \
	(0x10000u | (pb) | ((uint32_t)(d) << 12) | ((uint32_t)(l) << 8) | (xx))

static void select_ca(unsigned int a, unsigned int b, unsigned int mask, uint8_t shift)
{
	csr_wr(0x20072u, a);
	csr_wr(0x20073u, b);
	csr_wr(0x2007eu, 0);
	csr_wr(0x2007au, mask);
	csr_wr(0x2f0a0u, 1);
	acsm_delay_dfi_clks(32, shift);
	csr_wr(0x2f0a0u, 0);
}

static int slow_mr12(struct train_ctx *c, uint8_t ps, uint8_t shift)
{
	uint16_t words[32];
	uint16_t route = csr_rd(0x2002au + ps), burst = csr_rd(0x20041u + ps);
	int rc = 0;

	csr_wr(0x2007eu, 0);
	csr_wr(0x2007au, 0xff);
	csr_wr(0x20042u, 0x100u | clk_mult(c->freq, 4));
	csr_wr(0x20044u, 6);
	csr_wr(0x2002au + ps, 1);
	csr_wr(0x20041u + ps, 0);
	timer_delay_us(11);
	for (unsigned int unit = 0; unit < 4 && !rc; unit++) {
		unsigned int ch = unit & 1u, rank = unit >> 1, cs = 1u << rank;
		uint8_t op = mb_rd8((ch ? MB_MR12_B0 : MB_MR12_A0) + rank);
		uint32_t polls = 0;

		if (!((ch ? c->cs_b : c->cs_a) & cs))
			continue;
		select_ca(ch ? 0 : c->cs_a, ch ? c->cs_b : 0, ch ? 0xf : 0xf0, shift);
		lpca_mr12(cs, op, words);
		for (unsigned int i = 0; i < 32; i++)
			wr16(ACSM_SRAM_ARC + 2 * i, words[i]);
		for (unsigned int i = 0; i < 32; i++)
			if (rd16(ACSM_SRAM_ARC + 2 * i) != words[i])
				rc = -1;
		if (!rc)
			rc = acsm_run_oneshot(ps, 0, 7, 0, shift, &polls);
		log_words(0, LOG_ID_ASSERT, 7, 0x460u, unit, op, rc, polls,
			  csr_rd(0x20042u), csr_rd(0x20044u));
	}
	csr_wr(0x2007au, 0xff);
	csr_wr(0x20042u, 0);
	csr_wr(0x20044u, 0);
	timer_delay_us(11);
	csr_wr(0x2002au + ps, route);
	csr_wr(0x20041u + ps, burst);
	select_ca(c->cs_a, c->cs_b, 0, shift);
	return rc;
}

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

	int slow = c->freq == 6400 && MB_GET(DfiFreqRatio) == 4 &&
		   !MB_GET(Quickboot) && !(MB_GET(MsgMisc) & 0x88u);

	if (slow && slow_mr12(c, ps, shift))
		return TRAIN_FAIL;

	/* Propagate MR12 CA VREF unless suppressed by MsgMisc[7] */
	for (r = 0; r < 2; r++) {
		uint8_t mr12_a = mb_rd8(MB_MR12_A0 + r);
		uint8_t mr12_b = mb_rd8(MB_MR12_B0 + r);

		if (c->cs_a & (1u << r)) {
			if (!slow && !(MB_GET(MsgMisc) & 0x80u)) {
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
