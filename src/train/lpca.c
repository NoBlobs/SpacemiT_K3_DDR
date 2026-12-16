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

/* AN13 cold PMU path. Keep quickboot and other rates separate. */
int cold_ca_enabled(const struct train_ctx *c)
{
	return c->freq == 6400 && (c->seq & 0x1001u) == 0x1001u &&
	       MB_GET(DfiFreqRatio) == 4 && MB_GET(MsgMisc) == 1 && !MB_GET(Quickboot);
}

enum batch { FLUSH, MR28, ZQ, SETUP, CA12, TABLE, SWITCH, RDC_ZERO = 8, RDC_ONES };

static void slow_clock(const struct train_ctx *c, int on)
{
	csr_wr(0x2007eu, 0);
	csr_wr(0x2007au, 0xff);
	csr_wr(0x20042u, on ? 0x100u | clk_mult(c->freq, 4) : 0);
	csr_wr(0x20044u, on ? 6 : 0);
	timer_delay_us(11);
}

/* Regenerate the same stream for a separate read-only verification pass. */
static unsigned int emit(unsigned int *pos, const uint16_t *words, unsigned int n, int verify)
{
	unsigned int bad = 0;

	for (unsigned int i = 0; i < n; i++) {
		uint32_t addr = ACSM_SRAM_ARC + 2u * (*pos)++;

		if (!verify) {
			wr16(addr, words[i]);
		} else {
			uint16_t got = rd16(addr);

			if (got != words[i] && !bad++)
				log_words(0, LOG_ID_ASSERT, 4, 0x487u, *pos - 1, words[i], got);
		}
	}
	return bad;
}

static int cold_launch(uint8_t ps, uint8_t shift, enum batch batch, unsigned int unit)
{
	/* Active table order from chapter 07, MR16 first. */
	static const uint8_t table[][2] = {
		{16, MB_MR16_A0}, {19, MB_MR19_A0}, {18, MB_MR18_A0},
		{1, MB_MR1_A0}, {2, MB_MR2_A0}, {3, MB_MR3_A0},
		{10, MB_MR10_A0}, {11, MB_MR11_A0}, {17, MB_MR17_A0},
		{12, MB_MR12_A0}, {14, MB_MR14_A0}, {15, MB_MR15_A0},
		{20, MB_MR20_A0}, {22, MB_MR22_A0}, {24, MB_MR24_A0},
		{30, MB_MR30_A0}, {37, MB_MR37_A0}, {40, MB_MR40_A0}, {41, MB_MR41_A0}
	};
	unsigned int cs = unit == 4 ? 3 : 1u << (unit >> 1);
	unsigned int idx = unit == 4 ? 0 : 2 * (unit & 1u) + (unit >> 1);
	unsigned int pos = 0, bad, count = batch == TABLE ? sizeof(table)/sizeof(table[0]) :
					   batch == SETUP ? 2 : 1;
	uint16_t buf[16];
	uint32_t polls = 0;
	int rc;

	for (int verify = 0; verify < 2; verify++) {
		pos = 0;
		acsm_pack_nop(4, buf);
		bad = emit(&pos, buf, 8, verify);
		if (batch == ZQ) {
			uint16_t mpc[8] = { acsm_mpc25_hw0(cs, 0x86), 0, 0, acsm_cs_hw3(cs),
					    acsm_mpc26_hw0(0, 0x86), 0, 0, 0 };

			bad += emit(&pos, mpc, 8, verify);
			acsm_pack_nop(15, buf);
			bad += emit(&pos, buf, 8, verify);
		} else if (batch == RDC_ZERO || batch == RDC_ONES) {
			static const uint8_t ma[] = { 20, 33, 34, 31, 32 };

			for (unsigned int i = 0; i < sizeof(ma); i++) {
				uint8_t op = i == 0 ? 2 : (i <= 2 && batch == RDC_ONES ? 0xff : 0);

				acsm_slow_mrw(cs, ma[i], op, buf);
				bad += emit(&pos, buf, 16, verify);
				acsm_pack_nop(5, buf);
				bad += emit(&pos, buf, 8, verify);
			}
		} else if (batch != FLUSH) {
			for (unsigned int i = 0; i < count; i++) {
				unsigned int row = batch == SETUP && i ? 3 : i;
				unsigned int ma = table[row][0], off = table[row][1];

				if (batch == MR28) {
					ma = 28;
					off = MB_MR28_A0;
				} else if (batch == CA12) {
					ma = 12;
					off = MB_MR12_A0;
				}
				int local = ma == 12 || ma == 14 || ma == 15 || ma == 17 ||
					    ma == 24 || ma == 30;
				uint8_t op = mb_rd8(off + (local ? idx : 0));

				if (ma == 16)
					op = batch == SETUP ? 0x40 : (op & 0xfb) | (batch == SWITCH ? 0x45 : 0x41);
				acsm_slow_mrw(cs, ma, op, buf);
				bad += emit(&pos, buf, 16, verify);
				if (ma == 16) {
					acsm_pack_nop(23, buf);
					bad += emit(&pos, buf, 8, verify);
				}
				acsm_pack_nop(5, buf);
				bad += emit(&pos, buf, 8, verify);
			}
		}
	}
	rc = bad ? -1 : acsm_run_oneshot(ps, 0, pos / 4 - 1, 0, shift, &polls);
	log_words(0, LOG_ID_ASSERT, 8, 0x480u + batch, unit, pos / 4, bad, polls,
		  csr_rd(0x20041u + ps), csr_rd(0x2002au + ps), rc);
	return rc;
}

/* r181 diagnostic: repeat the RDC MRWs with AN12 clocking. */
int slow_rdc_control(const struct train_ctx *c, uint8_t ps, uint8_t shift,
		     unsigned int rank, int ones)
{
	int rc = 0;

	if (!cold_ca_enabled(c) || csr_rd(0x20042u) || csr_rd(0x20044u) ||
	    csr_rd(0x20041u + ps) || csr_rd(0x2002au + ps) != 1)
		return -1;
	for (unsigned int ch = 0; ch < 2 && !rc; ch++) {
		if (!((ch ? c->cs_b : c->cs_a) & (1u << rank)))
			continue;
		slow_clock(c, 1);
		select_ca(ch ? 0 : c->cs_a, ch ? c->cs_b : 0, ch ? 0xf : 0xf0, shift);
		rc = cold_launch(ps, shift, ones ? RDC_ONES : RDC_ZERO, 2 * rank + ch);
		slow_clock(c, 0);
	}
	select_ca(c->cs_a, c->cs_b, 0, shift);
	return rc;
}

int cold_ca_batches(const struct train_ctx *c, uint8_t ps, uint8_t shift, int post)
{
	int rc = 0;

	csr_wr(0x2002au + ps, 1);
	csr_wr(0x20041u + ps, 0);
	for (unsigned int b = post ? CA12 : FLUSH; b <= (post ? SWITCH : SETUP) && !rc; b++) {
		int both = b == FLUSH || b == ZQ || b == SWITCH;

		for (unsigned int u = both ? 4 : 0; u < (both ? 5u : 4u) && !rc; u++) {
			unsigned int ch = u & 1u;

			if (!both && !((ch ? c->cs_b : c->cs_a) & (1u << (u >> 1))))
				continue;
			slow_clock(c, 1);
			select_ca(both || !ch ? c->cs_a : 0, both || ch ? c->cs_b : 0,
				  both ? 0 : ch ? 0xf : 0xf0, shift);
			rc = cold_launch(ps, shift, b, u);
			if (!rc && b == SETUP)
				rc = cold_launch(ps, shift, ZQ, u);
			if (rc || b != ZQ)
				slow_clock(c, 0);
		}
		select_ca(c->cs_a, c->cs_b, 0, shift);
	}
	return rc;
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

	if (slow && (cold_ca_enabled(c) ? cold_ca_batches(c, ps, shift, 1) : slow_mr12(c, ps, shift)))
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
