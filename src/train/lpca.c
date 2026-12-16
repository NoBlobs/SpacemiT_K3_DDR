// SPDX-License-Identifier: GPL-2.0-or-later
/* Copyright (C) 2026 Thalles Campagnani */
/**
 * LPCA (``SequenceCtrl[12]``): CA/CS group ``0x03`` setup and the ``MR12``
 * (VREF-CA) propagation (``docsClean/07``).
 *
 * At 6400 MT/s, ratio 4, outside quickboot, the mode registers are written
 * with the low-speed (slow-clock) MRW of answers AN12-AN17, one channel and
 * rank at a time. The cold path (:c:func:`cold_ca_enabled`) also sends the
 * whole DRAM initialization table this way, in batches.
 */
/**/
#include <stdint.h>
#include "common/msgblk.h"
#include "common/log.h"
#include "hal/mmio.h"
#include "hal/timer.h"
#include "train/acsm.h"
#include "train/devinit_calc.h"
#include "train/train.h"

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
 * Select the channels and ranks the next ACSM commands go to, and pulse the
 * channel commit.
 *
 * Args:
 *     a: ``CsPresentChA`` value for ``0x020072`` (0 = channel A off).
 *     b: ``CsPresentChB`` value for ``0x020073`` (0 = channel B off).
 *     mask: ``0x02007a`` channel-disable mask (``0xf0`` masks B, ``0x0f`` masks A).
 *     shift: From :c:func:`delay_shift`.
 */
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

/**
 * Whether the cold CA path of answer AN13 applies: 6400 MT/s, DevInit and
 * LPCA both enabled, ratio 4, ``MsgMisc = 1``, not quickboot (quickboot and
 * other rates are kept apart).
 *
 * Args:
 *     c: Training context.
 *
 * Returns:
 *     Non-zero when it applies.
 */
int cold_ca_enabled(const struct train_ctx *c)
{
	return c->freq == 6400 && (c->seq & 0x1001u) == 0x1001u &&
	       MB_GET(DfiFreqRatio) == 4 && MB_GET(MsgMisc) == 1 && !MB_GET(Quickboot);
}

/**
 * Batches of the cold CA path, in launch order. ``POST_SWITCH`` is the FSP
 * settle after ``SWITCH``.
 */
enum batch { FLUSH, MR28, ZQ, SETUP, CA12, TABLE, SWITCH, POST_SWITCH = 8 };

/**
 * Switch the ACSM to the slow clock for low-speed MRWs, or back.
 *
 * Args:
 *     c: Training context.
 *     on: Non-zero to switch the slow clock on.
 */
static void slow_clock(const struct train_ctx *c, int on)
{
	csr_wr(0x2007eu, 0);
	csr_wr(0x2007au, 0xff);
	csr_wr(0x20042u, on ? 0x100u | clk_mult(c->freq, 4) : 0);
	csr_wr(0x20044u, on ? 6 : 0);
	timer_delay_us(11);
}

/**
 * Write halfwords to the ACSM SRAM at a position, or, in the verification
 * pass, compare them with the SRAM (the same stream is generated twice).
 *
 * Args:
 *     pos: Position in halfwords; advanced by ``n``.
 *     words: Halfwords.
 *     n: Number of halfwords.
 *     verify: 0 to write, non-zero to compare.
 *
 * Returns:
 *     Number of mismatches (verification pass).
 */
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

/**
 * Build and run one batch of the cold CA path for one unit.
 *
 * The burst is written to slot 0 directly, then generated again and read
 * back; a mismatch is logged (tag ``0x487``) and the batch is not run. Each
 * launch is logged with tag ``0x480 + batch``.
 *
 * Args:
 *     ps: Pstate offset.
 *     shift: From :c:func:`delay_shift`.
 *     batch: The batch.
 *     unit: ``2 * rank + channel`` (0-3), or 4 for both channels and ranks.
 *
 * Returns:
 *     0, or -1 on a write mismatch or a one-shot timeout.
 */
static int cold_launch(uint8_t ps, uint8_t shift, enum batch batch, unsigned int unit)
{
	/* AN14 cold table. MR46 is zero on the K3 main-lane path. */
	static const uint8_t table[][2] = {
		{16, MB_MR16_A0}, {18, MB_MR18_A0}, {1, MB_MR1_A0},
		{2, MB_MR2_A0}, {3, MB_MR3_A0}, {20, MB_MR20_A0},
		{10, MB_MR10_A0}, {28, MB_MR28_A0}, {41, MB_MR41_A0},
		{46, 0}, {17, MB_MR17_A0}, {11, MB_MR11_A0},
		{13, MB_MR13_A0}, {21, MB_MR21_A0}, {22, MB_MR22_A0},
		{25, MB_MR25_A0}, {12, MB_MR12_A0}, {14, MB_MR14_A0},
		{15, MB_MR15_A0}, {24, MB_MR24_A0}, {30, MB_MR30_A0},
		{19, MB_MR19_A0}
	};
	static const uint8_t flush[] = { 7, 9, 0, 149, 15, 0, 9 };
	unsigned int cs = unit == 4 ? 3 : 1u << (unit >> 1);
	unsigned int idx = unit == 4 ? 0 : 2 * (unit & 1u) + (unit >> 1);
	unsigned int pos = 0, bad, count = batch == TABLE ? sizeof(table)/sizeof(table[0]) :
					   batch == SETUP ? 2 : 1;
	uint16_t buf[16];
	uint32_t polls = 0;
	int rc;

	for (int verify = 0; verify < 2; verify++) {
		pos = 0;
		bad = 0;
		if (batch != FLUSH) {
			acsm_pack_nop(4, buf);
			bad = emit(&pos, buf, 8, verify);
		}
		if (batch == POST_SWITCH) {
			acsm_pack_nop(23, buf);
			bad += emit(&pos, buf, 8, verify);
			acsm_pack_nop(5, buf);
			bad += emit(&pos, buf, 8, verify);
		} else if (batch == ZQ) {
			uint16_t mpc[8] = { acsm_mpc25_hw0(cs, 0x86), 0, 0, acsm_cs_hw3(cs),
					    acsm_mpc26_hw0(0, 0x86), 0, 0, 0 };

			bad += emit(&pos, mpc, 8, verify);
			acsm_pack_nop(15, buf);
			bad += emit(&pos, buf, 8, verify);
		} else if (batch != FLUSH) {
			for (unsigned int i = 0; i < count; i++) {
				unsigned int row = batch == SETUP && i ? 2 : i;
				unsigned int ma = table[row][0], off = table[row][1];

				if (batch == MR28) {
					ma = 28;
					off = MB_MR28_A0;
				} else if (batch == CA12) {
					ma = 12;
					off = MB_MR12_A0;
				}
				uint8_t op = ma == 46 ? 0 : mb_rd8(off + idx);

				if (ma == 16)
					op = batch == SETUP ? 0x40 : (op & 0xfb) | (batch == SWITCH ? 0x45 : 0x41);
				if (ma == 3) {
					for (unsigned int k = 0; k < 3; k++) {
						if (k == 1)
							acsm_mr3_preamble(cs, buf);
						else
							acsm_pack_nop(5, buf);
						bad += emit(&pos, buf, 8, verify);
					}
				}
				acsm_slow_mrw(cs, ma, op, buf);
				bad += emit(&pos, buf, 16, verify);
				if (batch == SWITCH)
					continue;
				if (ma == 16) {
					acsm_pack_nop(23, buf);
					bad += emit(&pos, buf, 8, verify);
				}
				acsm_pack_nop(5, buf);
				bad += emit(&pos, buf, 8, verify);
			}
		}
		for (unsigned int k = batch == FLUSH ? 0 : 4; k < sizeof(flush); k++) {
			acsm_pack_nop(flush[k], buf);
			bad += emit(&pos, buf, 8, verify);
		}
	}
	rc = bad ? -1 : acsm_run_oneshot(ps, 0, pos / 4 - 1, 0, shift, &polls);
	log_words(0, LOG_ID_ASSERT, 8, 0x480u + batch, unit, pos / 4, bad, polls,
		  csr_rd(0x20041u + ps), csr_rd(0x2002au + ps), rc);
	return rc;
}

/**
 * Run the cold CA batches: before LPCA (``post`` = 0) the flush, ``MR28``,
 * ZQ and setup batches; after it (``post`` = 1) the ``MR12``, table and FSP
 * switch batches. Per-unit batches run once per present channel and rank,
 * the others once for both. AN17 keeps both FSP launches at low speed
 * and updates the read mode between them when MR1 or MR20 requires it.
 *
 * Args:
 *     c: Training context.
 *     ps: Pstate offset.
 *     shift: From :c:func:`delay_shift`.
 *     post: 0 before LPCA, 1 after.
 *
 * Returns:
 *     0, or the first failing launch's error.
 */
int cold_ca_batches(const struct train_ctx *c, uint8_t ps, uint8_t shift, int post)
{
	int rc = 0;

	csr_wr(0x2002au + ps, 1);
	csr_wr(0x20041u + ps, 0);
	for (unsigned int b = post ? CA12 : FLUSH; b <= (post ? SWITCH : SETUP) && !rc; b++) {
		int both = b == FLUSH || b == ZQ || b == SWITCH;
		uint8_t mr1 = MB_GET(MR1_A0), mr20 = MB_GET(MR20_A0);

		if (b == SWITCH && !(mr1 & 8u) && !(mr20 & 15u))
			continue;

		for (unsigned int u = both ? 4 : 0; u < (both ? 5u : 4u) && !rc; u++) {
			unsigned int ch = u & 1u;

			if (!both && !((ch ? c->cs_b : c->cs_a) & (1u << (u >> 1))))
				continue;
			slow_clock(c, 1);
			select_ca(both || !ch ? c->cs_a : 0, both || ch ? c->cs_b : 0,
				  both ? 0 : ch ? 0xf : 0xf0, shift);
			rc = cold_launch(ps, shift, b, u);
			if (!rc && b == SWITCH) {
				/* AN17: both waits include at least eight DFI clocks. */
				uint8_t mult = clk_mult(c->freq, 4);

				acsm_delay_dfi_clks(ps_or_clks(15000, 8, c->freq, 4, mult, 1), shift);
				csr_wr(0x20015u + ps, (mr20 & 12u) | ((mr1 >> 3) & 1u));
				csr_wr(0x1f00bu + ps, (mr20 & 3u) ? 0 : 2);
				csr_wr(0x1f005u + ps, (mr20 & 3u) ? 0 : 1);
				acsm_delay_dfi_clks(ps_or_clks(200000, 8, c->freq, 4, mult, 1), shift);
				rc = cold_launch(ps, shift, POST_SWITCH, u);
				log_words(0, LOG_ID_ASSERT, 6, 0x4a7u, mr1, MB_GET(MR10_A0),
					  mr20, (mr20 & 12u) | ((mr1 >> 3) & 1u),
					  csr_rd(0x20015u + ps));
			}
			if (!rc && b == SETUP)
				rc = cold_launch(ps, shift, ZQ, u);
			if (rc || b != ZQ)
				slow_clock(c, 0);
		}
		select_ca(c->cs_a, c->cs_b, 0, shift);
	}
	return rc;
}

/**
 * Write ``MR12`` of every present channel and rank with the low-speed MRW,
 * then restore the routing and both channels.
 *
 * Args:
 *     c: Training context.
 *     ps: Pstate offset.
 *     shift: From :c:func:`delay_shift`.
 *
 * Returns:
 *     0, or -1 on a write mismatch or a one-shot timeout.
 */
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

/**
 * Run LPCA: the group ``0x03`` CA/CS setup, the ``MR12`` writes (low-speed
 * at 6400 MT/s, else a normal MRW to channel A unless ``MsgMisc[7]``), the
 * ``TrainedVREFCA_*`` outputs, the clear of ``0x01<d><l>80`` and the commit
 * triad.
 *
 * Args:
 *     c: Training context.
 *
 * Returns:
 *     ``TRAIN_FAIL`` if an MRW fails, else ``TRAIN_OK``.
 */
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
	for (r = 0; r < 4; r++) {
		static const uint8_t ma = 12;
		uint8_t op = mb_rd8(MB_MR12_A0 + r);

		if (!train_present(c, r))
			continue;
		if (!slow && !(MB_GET(MsgMisc) & 0x80u) &&
		    acsm_unit_mrw(ps, shift, r, &ma, &op, 1, &polls))
			return TRAIN_FAIL;
		mb_wr8(vref_ca_off[r], op);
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
