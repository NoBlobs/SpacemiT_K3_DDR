// SPDX-License-Identifier: GPL-2.0-or-later
/* Copyright (C) 2026 Thalles Campagnani */
/**
 * RxEn (``SequenceCtrl[2]``): receive enable (read gate) training
 * (``docsClean/07``).
 *
 * On K3 (``MR20_A0[1:0] != 0``) mode 0 runs (:c:func:`rxen_mode0`): per
 * channel and rank at ratio 4, a preamble sync (phase 1), a coarse search for
 * three error-free passes in a row (phase 2) and a hardware fine settle
 * (phase 3), then the gate delay is committed to ``0x01<d>0<0x20+rank>``. The
 * mode ``0x10`` path of :c:func:`stage_rxen` is the older per-lane sweep.
 * Many static arrays keep diagnostic samples, streamed after the commit so the
 * mailbox does not disturb the timing.
 */
/**/
#include <stdint.h>
#include "common/log.h"
#include "common/msgblk.h"
#include "hal/mmio.h"
#include "hal/timer.h"
#include "train/acsm.h"
#include "train/devinit_calc.h"
#include "train/rxen.h"

/** Lanes per dbyte, DBI lane 8 included. */
#define NLANES		9u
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
 * Encode a sweep step for the mode ``0x10`` path: coarse ``step >> 4`` in
 * bits 15:10, fine ``(step & 15) << 1`` in bits 9:5.
 *
 * Args:
 *     step: Sweep step, ``0..127``.
 *
 * Returns:
 *     The ``0x01<d><l>aa`` value.
 */
static uint16_t rxen_encode_aa(unsigned int step)
{
	unsigned int coarse = step >> 4;
	unsigned int fine = (step & 0x0fu) << 1;

	return (uint16_t)((coarse << 10) | (fine << 5));
}

/**
 * The 5-write sticky clear of ``0x01f0bb``.
 *
 * Args:
 *     pb: Pstate bank offset.
 */
static void rxen_sticky_clear_init(uint32_t pb)
{
	static const uint16_t seq[5] = { 0x0000, 0x01ff, 0x03ff, 0x01ff, 0x0000 };
	unsigned int i;

	for (i = 0; i < 5; i++)
		csr_wr(DB_CSR(pb, 0xf, 0, 0xbb), seq[i]);
}

/**
 * Clear the sticky compare results (``0x01f0bb = 0x3ff -> 0``).
 *
 * Args:
 *     pb: Pstate bank offset.
 */
static void rxen_sticky_clear(uint32_t pb)
{
	csr_wr(DB_CSR(pb, 0xf, 0, 0xbb), 0x03ffu);
	csr_wr(DB_CSR(pb, 0xf, 0, 0xbb), 0);
}

/**
 * Commit triad for the delay CSRs: ``0x20028 = 1``, ``0x2f0a5 = 1``, ``0x2f077 = 0``.
 */
static void rxen_commit_triad(void)
{
	csr_wr(0x20028u, 1);
	csr_wr(0x2f0a5u, 1);
	csr_wr(0x2f077u, 0);
}

/**
 * The ``+0x20`` fine step of ``0x01<d>0aa`` (fine ``[5:0]``, coarse
 * ``[15:10]``), with the carry into the coarse field.
 *
 * Args:
 *     aa: Tracker value.
 *
 * Returns:
 *     The stepped value.
 */
static uint16_t aa_fine_step(uint16_t aa)
{
	uint16_t n = (uint16_t)(aa + 0x20u);

	return (n & 0x03c0u) ? (uint16_t)(aa - 0x20u + 0x0400u) : n;
}

/**
 * Apply the ``+0x20`` fine step to the trackers of the active dbytes only
 * (answer AN11: inactive trackers keep their broadcast seed).
 *
 * Args:
 *     pb: Pstate bank offset.
 *     mask: Active dbytes.
 */
static void aa_step_active(uint32_t pb, unsigned int mask)
{
	unsigned int d;

	/* AN11: leave inactive trackers at their broadcast seed. */
	for (d = 0; d < 4; d++) {
		uint32_t addr = DB_CSR(pb, d, 0, 0xaa);

		if (mask & (1u << d))
			csr_wr(addr, aa_fine_step(csr_rd(addr)));
	}
}

/**
 * Slot generator for the opening and closing MRWs, with the arguments packed
 * in one word for :c:func:`rxen_load_mrw`.
 *
 * Args:
 *     e: Slot.
 *     shadows: ``MR10`` (bits 7:0), ``MR18`` (bits 15:8), chip select (bits 17:16).
 *     o: Receives the slot.
 */
static void rxen_tmp_slot(unsigned int e, unsigned int shadows, uint16_t o[4])
{
	acsm_rxen_mr_slot(e, shadows >> 16, shadows & 0xffu, (shadows >> 8) & 0xffu, o);
}

/**
 * Write an MRW block to slot 0 directly and verify all of it before any
 * launch (answer AN10: never switch access modes on a mismatch).
 *
 * Args:
 *     ps: Pstate offset (for the logged routing CSRs).
 *     n: Number of slots.
 *     gen: Slot generator.
 *     arg: Argument passed to the generator.
 *
 * Returns:
 *     0, or 1 on a mismatch (logged with tag ``0x3e1``).
 */
static unsigned int rxen_load_mrw(uint8_t ps, unsigned int n,
				  void (*gen)(unsigned int, unsigned int, uint16_t *),
				  unsigned int arg)
{
	unsigned int bad = 0;
	uint16_t words[4];

	for (unsigned int e = 0; e < n; e++) {
		gen(e, arg, words);
		for (unsigned int k = 0; k < 4; k++)
			wr16(ACSM_SRAM_ARC + 8 * e + 2 * k, words[k]);
	}
	for (unsigned int e = 0; e < n; e++) {
		gen(e, arg, words);
		for (unsigned int k = 0; k < 4; k++)
			bad += rd16(ACSM_SRAM_ARC + 8 * e + 2 * k) != words[k];
	}
	if (!bad)
		return 0;
	log_words(0, LOG_ID_ASSERT, 5, 0x3e1u, n, bad, csr_rd(0x2002au + ps),
		  csr_rd(0x20041u + ps));
	return 1; /* AN10: never switch access modes on a mismatch. */
}

/**
 * Select the channels and ranks the next commands go to, and pulse the
 * channel commit.
 *
 * Args:
 *     a: ``0x020072`` (channel A chip selects, 0 = off).
 *     b: ``0x020073`` (channel B chip selects, 0 = off).
 *     mask: ``0x02007a`` channel-disable mask.
 *     shift: From :c:func:`delay_shift`.
 */
static void rxen_channels(unsigned int a, unsigned int b, unsigned int mask, uint8_t shift)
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
 * Step 1 of mode 0: ACSM routing for the stage (``0x03f084 = 0``,
 * ``0x01f00a = 0``, ``0x02002a = 1``, ``0x020041 = 1``).
 *
 * Args:
 *     pb: Pstate bank offset.
 *     ps: Pstate offset.
 */
static void rxen_route(uint32_t pb, uint8_t ps)
{
	/* 1. routing and pattern generator */
	csr_wr(0x3f084u, 0);
	csr_wr(DB_CSR(pb, 0xf, 0, 0x0a), 0);
	csr_wr(0x2002au + ps, 1);
	csr_wr(0x20041u + ps, 1);
}

/**
 * Mode-0 teardown: detector off, routing back, ``0x020041 = 0``, channel
 * commit.
 *
 * Args:
 *     pb: Pstate bank offset.
 *     ps: Pstate offset.
 *     shift: From :c:func:`delay_shift`.
 */
static void rxen_teardown(uint32_t pb, uint8_t ps, uint8_t shift)
{
	/* teardown */
	csr_wr(DB_CSR(pb, 0xf, 0, 0xa7), 0);
	csr_wr(DB_CSR(pb, 0xf, 0, 0xa2), 0x0020);
	csr_wr(DB_CSR(pb, 0xf, 0, 0xa2), 0);
	csr_wr(0x2f059u, 0);
	csr_wr(DB_CSR(pb, 0xf, 0, 0xb1), 0);
	csr_wr(0x3f084u, 1);
	csr_wr(DB_CSR(pb, 0xf, 0, 0x0a), 1);
	csr_wr(0x20041u + ps, 0);
	csr_wr(0x2f0a0u, 1);
	acsm_delay_dfi_clks(32, shift);
	csr_wr(0x2f0a0u, 0);
}

/**
 * RxEn mode 0 (``MR20_A0[1:0] != 0``, the K3 path): the "complete register
 * sequence" of ``docsClean/07`` (``e56f1e7``) with the slot-0 bursts of
 * phases 1 and 2.
 *
 * At ratio 4 each channel and rank is a separate unit (answer AN6: A0, B0,
 * A1, B1) with its own temporary MRs; only the selected channel is
 * committed. Phase 1 and phase 3 run their bursts as separate launches
 * (97 and 65) instead of one auto-repeat (runs r166, r167). Aborts before a
 * launch if the SRAM read-back fails.
 *
 * Args:
 *     c: Training context.
 *     pb: Pstate bank offset.
 *     ps: Pstate offset.
 *     shift: From :c:func:`delay_shift`.
 *
 * Returns:
 *     ``TRAIN_FAIL`` on an ACSM error, else :c:func:`rxen_status`.
 */
static enum train_status rxen_mode0(struct train_ctx *c, uint32_t pb, uint8_t ps,
				    uint8_t shift)
{
	static const uint8_t pat_ma[4] = { 33, 34, 31, 32 };
	static const uint8_t pat_op[4] = { 0, 0, 0, 0 };
	uint8_t tmp_ma[3] = { 10, 46, 18 };
	uint8_t tmp_op[3] = { 0x59, 0x00, (uint8_t)(mb_rd8(MB_MR18_A0) | 0x10u) };
	uint32_t polls = 0;
	unsigned int r, d, l, s, pass, n1, n2;
	uint8_t locked[2] = { 0 };

	const int per_unit = MB_GET(DfiFreqRatio) == 4;
	if (!per_unit)
		rxen_route(pb, ps);
	for (s = 0x61; s <= 0x64; s++)
		csr_wr(0x70000u | s, 0);
	for (l = 0; l < NLANES; l++)
		for (s = 0x24; s <= 0x2b; s++)
			csr_wr(0x70000u | (l << 8) | s, 0);

	if (!per_unit && (acsm_mrw_burst(ps, shift, 3, tmp_ma, tmp_op, 3, &polls) ||
			  acsm_mrw_burst(ps, shift, 3, pat_ma, pat_op, 4, &polls))) {
		log_words(0, LOG_ID_ASSERT, 3, __LINE__, polls, csr_rd(0x20021u));
		return TRAIN_FAIL;
	}

	/* AN6: A0, B0, A1, B1. Only commit the selected channel. */
	for (unsigned int unit = 0; unit < (per_unit ? 4u : 2u); unit++) {
		unsigned int ch = per_unit ? unit & 1u : 0;
		r = per_unit ? unit / 2 : unit;
		/* Experiment 098: defer UART output until after the RxEn commit. */
		static const uint8_t rxoff[] = { 0xa3, 0xf, 0, 0xa, 5, 0xb, 0x57, 0xa2, 0xb5 };
		static uint16_t rx[4][9];
		static uint16_t detector[4][4], route[3], gates[4];
		static uint32_t sync_counts[2][4];
		static uint16_t sync_aa[4][4];
		static uint16_t trace[40][4][3];
		static uint8_t locked_at[40];
		uint16_t aa[4], p1[4], p2[4], p3[4], cm[4];
		uint32_t b7b8 = 0, b7b8_1 = 0;
		uint8_t hist[4] = { 0xff, 0xff, 0xff, 0xff };
		unsigned int done = 0, bad, required = rxen_required(c, r);

		if (per_unit)
			required &= ch ? 12u : 3u;
		if (!required)
			continue;
		if (per_unit)
			rxen_channels(ch ? 0 : c->cs_a, ch ? c->cs_b : 0,
				      ch ? 0x0f : 0xf0, shift);
		unsigned int idx = 2 * ch + r, cs = 1u << r;
		if (per_unit)
			rxen_route(pb, ps);
		/* 2. the 16-entry setup table */
		csr_wr(0x2f059u, 0x0003);
		csr_wr(DB_CSR(pb, 0xf, 0xf, 0xb5), 0);
		csr_wr(DB_CSR(pb, 0xf, 0, 0xb5), 1);
		csr_wr(DB_CSR(pb, 0xf, 0, 0xb3), 0);
		csr_wr(DB_CSR(pb, 0xf, 0, 0xb4), 0);
		csr_wr(DB_CSR(pb, 0xf, 0, 0xb0), 0x0030);
		csr_wr(0x7f060u, 0x0001);
		csr_wr(0x7f065u, 0x01ff);
		csr_wr(0x7ff26u, 0);
		csr_wr(0x7ff27u, 0);
		csr_wr(DB_CSR(pb, 0xf, 0, 0xb1), 0x0182);
		csr_wr(DB_CSR(pb, 0xf, 0xf, 0xaa), 0x0800);
		for (d = 0; d < 4; d++)
			sync_aa[0][d] = csr_rd(DB_CSR(pb, d, 0, 0xaa));
		csr_wr(DB_CSR(pb, 0xf, 0xf, 0xbe), 0);
		csr_wr(DB_CSR(pb, 0xf, 0, 0xbe), 1);
		csr_wr(DB_CSR(pb, 0xf, 0, 0xa7), 0x0200);
		csr_wr(DB_CSR(pb, 0xf, 0, 0xa2), 0x0002);
		for (d = 0; d < 4; d++)
			if (!(required & (1u << d)))
				csr_wr(DB_CSR(pb, d, 0xf, 0xb5), 0);
		rxen_sticky_clear_init(pb);
		csr_wr(0x20079u, 1);
		csr_wr(0x20079u, 0);

		if (per_unit) {
			unsigned int shadows = 0x59u | 0x1000u |
				((unsigned int)mb_rd8(MB_MR18_A0 + idx) << 8);

			gates[0] = csr_rd(0x20072u);
			gates[1] = csr_rd(0x20073u);
			gates[2] = csr_rd(0x2007eu);
			gates[3] = csr_rd(0x2007au);
			if (rxen_load_mrw(ps, 12, rxen_tmp_slot, shadows | (cs << 16)) ||
			    acsm_run_oneshot(ps, 0, 11, 0, shift, &polls) ||
			    rxen_load_mrw(ps, 20, acsm_rdc_zero_slot, cs) ||
			    acsm_run_oneshot(ps, 0, 19, 0, shift, &polls))
				goto acsm_fail;
		}

		/* 4. phase 1: preamble sync, burst slots 0..33 */
		csr_wr(DB_CSR(pb, 0xf, 0, 0xb9), 1);
		csr_wr(DB_CSR(pb, 0xf, 0, 0xba), 1);
		bad = acsm_load_rxen_burst(ps, 0, 1u << r, &n1);
		if (bad) {
			log_words(0, LOG_ID_ASSERT, 3, __LINE__, r, bad);
			goto acsm_fail;
		}
		for (d = 0; d < 4; d++)
			sync_aa[1][d] = csr_rd(DB_CSR(pb, d, 0, 0xaa));
		route[0] = csr_rd(0x2002au + ps);
		route[1] = csr_rd(0x20037u);
		route[2] = csr_rd(0x20041u + ps);
		for (d = 0; d < 4; d++) {
			for (unsigned int k = 0; k < sizeof(rxoff); k++)
				rx[d][k] = csr_rd(DB_CSR(pb, d, 0, rxoff[k]));
			detector[d][0] = csr_rd(DB_CSR(pb, d, 0, 0xa7));
			detector[d][1] = csr_rd(DB_CSR(pb, d, 0, 0xb1));
			detector[d][2] = csr_rd(DB_CSR(pb, d, 0, 0xb9));
			detector[d][3] = csr_rd(DB_CSR(pb, d, 0, 0xba));
		}
		/* r166: compare 97 separate launches with r165 auto-repeat.
		 * Leave aa and the counters untouched between launches. */
		static uint32_t path[8];
		unsigned int points = 0;

		if (per_unit) {
			for (unsigned int j = 1; j <= 97; j++) {
				if (acsm_run_oneshot(ps, 0, (uint16_t)(n1 - 1u), 0, shift, &polls))
					goto acsm_fail;
				if (j == 1 || !(j % 16) || j == 97) {
					uint32_t db = DB_CSR(pb, 2 * ch, 0, 0xaa);

					path[points++] = ((uint32_t)csr_rd(db) << 16) |
							 csr_rd(db + 0x1000u);
				}
			}
		} else if (acsm_run_oneshot(ps, 0, (uint16_t)(n1 - 1u), 0x0060, shift, &polls)) {
			goto acsm_fail;
		}
		for (d = 0; d < 4; d++)
			p1[d] = csr_rd(DB_CSR(pb, d, 0, 0xaa));
		for (d = 0; d < 4; d++)
			sync_counts[0][d] = ((uint32_t)csr_rd(DB_CSR(pb, d, 0, 0xb7)) << 16) |
					      csr_rd(DB_CSR(pb, d, 0, 0xb8));
		aa_step_active(pb, required);
		for (d = 0; d < 4; d++)
			sync_aa[2][d] = csr_rd(DB_CSR(pb, d, 0, 0xaa));
		if (acsm_run_oneshot(ps, 0, (uint16_t)(n1 - 1u), 0, shift, &polls))
			goto acsm_fail;
		for (d = 0; d < 4; d++)
			sync_aa[3][d] = csr_rd(DB_CSR(pb, d, 0, 0xaa));
		for (d = 0; d < 4; d++)
			sync_counts[1][d] = ((uint32_t)csr_rd(DB_CSR(pb, d, 0, 0xb7)) << 16) |
					      csr_rd(DB_CSR(pb, d, 0, 0xb8));
		rxen_sticky_clear(pb);

		/* 5. phase 2: coarse gate search, 3 consecutive b7 == 0; slots 0..35 */
		bad = acsm_load_rxen_burst(ps, 1, 1u << r, &n2);
		if (bad) {
			log_words(0, LOG_ID_ASSERT, 3, __LINE__, r, bad);
			goto acsm_fail;
		}
		csr_wr(DB_CSR(pb, 0xf, 0, 0xb3), 0x01ff);
		csr_wr(DB_CSR(pb, 0xf, 0, 0xb4), 0x01ff);
		csr_wr(DB_CSR(pb, 0xf, 0, 0xb1), 0x0081);
		csr_wr(DB_CSR(pb, 0xf, 0, 0xb0), 0x0030);
		for (pass = 0; pass < 40 && done != required; pass++) {
			if (acsm_run_oneshot(ps, 0, (uint16_t)(n2 - 1u), 0, shift, &polls))
				goto acsm_fail;
			for (d = 0; d < 4; d++) {
				trace[pass][d][0] = csr_rd(DB_CSR(pb, d, 0, 0xaa));
				trace[pass][d][1] = csr_rd(DB_CSR(pb, d, 0, 0xb7));
				trace[pass][d][2] = csr_rd(DB_CSR(pb, d, 0, 0xb8));
			}
			if (pass < 16) {
				b7b8 |= (uint32_t)(csr_rd(DB_CSR(pb, 0, 0, 0xb7)) != 0) << pass |
					(uint32_t)(csr_rd(DB_CSR(pb, 0, 0, 0xb8)) != 0) << (16 + pass);
				b7b8_1 |= (uint32_t)(csr_rd(DB_CSR(pb, 1, 0, 0xb7)) != 0) << pass |
					  (uint32_t)(csr_rd(DB_CSR(pb, 1, 0, 0xb8)) != 0) << (16 + pass);
			}
			done = 0;
			for (d = 0; d < 4; d++) {
				if (!(required & (1u << d)))
					continue;
				if (!rxen_match(&hist[d], trace[pass][d][1]))
					csr_wr(DB_CSR(pb, d, 0, 0xaa),
					       (uint16_t)(csr_rd(DB_CSR(pb, d, 0, 0xaa)) + 0x400u));
				else
					done |= 1u << d;
			}
			locked_at[pass] = done;
			rxen_sticky_clear(pb);
		}
		locked[r] |= done;
		for (d = 0; d < 4; d++)
			p2[d] = csr_rd(DB_CSR(pb, d, 0, 0xaa));

		/* 6. phase 3: offset, fine settle, commit */
		for (d = 0; d < 4; d++)
			if (required & (1u << d))
				csr_wr(DB_CSR(pb, d, 0, 0xaa), (uint16_t)(p2[d] + 0x800u));
		csr_wr(DB_CSR(pb, 0xf, 0, 0xb3), 0);
		csr_wr(DB_CSR(pb, 0xf, 0, 0xb4), 0);
		csr_wr(DB_CSR(pb, 0xf, 0, 0xb0), 0);
		aa_step_active(pb, required);
		csr_wr(DB_CSR(pb, 0xf, 0, 0xb5), 0);
		for (d = 0; d < 4; d++)
			csr_wr(DB_CSR(pb, d, 0, 0xb5), (required >> d) & 1u);
		csr_wr(DB_CSR(pb, 0xf, 0, 0xb1), 0x0081);
		/* r167: isolate Phase 3 repeat cadence, as in Phase 1. */
		static uint32_t settle[6];
		unsigned int samples = 0;

		if (per_unit) {
			for (unsigned int j = 1; j <= 65; j++) {
				if (acsm_run_oneshot(ps, 0, (uint16_t)(n2 - 1u), 0, shift, &polls))
					goto acsm_fail;
				if (j == 1 || !(j % 16) || j == 65) {
					uint32_t db = DB_CSR(pb, 2 * ch, 0, 0xaa);

					settle[samples++] = ((uint32_t)csr_rd(db) << 16) |
							   csr_rd(db + 0x1000u);
				}
			}
		} else if (acsm_run_oneshot(ps, 0, (uint16_t)(n2 - 1u), 0x0040, shift, &polls)) {
			goto acsm_fail;
		}
		for (d = 0; d < 4; d++) {
			uint16_t v;

			aa[d] = csr_rd(DB_CSR(pb, d, 0, 0xaa));
			p3[d] = aa[d];
			v = (uint16_t)(((aa[d] >> 4) & 0x0fc0u) + (aa[d] & 0x03ffu));
			cm[d] = v > 0x80u ? (uint16_t)(v - 0x80u) : 0;
			if (done & (1u << d))
				csr_wr(DB_CSR(pb, d, 0, 0x20u + r), cm[d]);
		}
		rxen_commit_triad();
		if (per_unit) {
			unsigned int restore = mb_rd8(MB_MR10_A0 + idx) |
				((unsigned int)mb_rd8(MB_MR18_A0 + idx) << 8) | (cs << 16);

			rxen_teardown(pb, ps, shift);
			if (rxen_load_mrw(ps, 12, rxen_tmp_slot, restore) ||
			    acsm_run_oneshot(ps, 0, 11, 0, shift, &polls))
				goto acsm_fail;
			log_words(0, LOG_ID_ASSERT, 4, 0x3e5u, unit, restore, polls);
		}
		for (d = 0; d < 4; d++)
			log_words(0, LOG_ID_ASSERT, 11, 0x3e6u, (unit << 16) | d,
				  rx[d][0], rx[d][1], rx[d][2], rx[d][3], rx[d][4],
				  rx[d][5], rx[d][6], rx[d][7], rx[d][8]);
		if (samples == 6)
			log_words(0, LOG_ID_ASSERT, 7, 0x454u + unit, settle[0], settle[1],
				  settle[2], settle[3], settle[4], settle[5]);
		if (points == 8)
			log_words(0, LOG_ID_ASSERT, 9, 0x450u + unit, path[0], path[1],
				  path[2], path[3], path[4], path[5], path[6], path[7]);
		/* One-based first completion pass, zero if never completed. */
		for (d = 0; d < 4; d++) {
			unsigned int first = 0, incomplete = 0;

			if (!(required & (1u << d)))
				continue;
			for (unsigned int n = 0; n < pass; n++) {
				incomplete += trace[n][d][1] + trace[n][d][2] != 8;
				if (locked_at[n] & (1u << d)) {
					first = n + 1;
					break;
				}
			}
			log_words(0, LOG_ID_ASSERT, 6, 0x3e4u, unit, d, first, incomplete, cm[d]);
		}
		if (per_unit)
			log_words(0, LOG_ID_ASSERT, 7, 0x3d0u, unit, required,
				  gates[0], gates[1], gates[2], gates[3]);
		for (d = 0; d < 4; d++)
			log_words(0, LOG_ID_ASSERT, 10, 0x3d1u, unit, d,
				  route[0], route[1], route[2], detector[d][0],
				  detector[d][1], detector[d][2], detector[d][3]);
		for (unsigned int n = 0; n < 2; n++)
			log_words(0, LOG_ID_ASSERT, 7, 0x3e2u, unit, n,
				  sync_counts[n][0], sync_counts[n][1],
				  sync_counts[n][2], sync_counts[n][3]);
		for (unsigned int n = 0; n < 4; n++)
			log_words(0, LOG_ID_ASSERT, 6, 0x3c2u + r, n,
				  sync_aa[n][0], sync_aa[n][1], sync_aa[n][2], sync_aa[n][3]);
		for (unsigned int n = 0; n < pass; n++) {
			uint32_t counts[4];

			for (d = 0; d < 4; d++)
				counts[d] = ((uint32_t)trace[n][d][1] << 16) | trace[n][d][2];
			log_words(0, LOG_ID_ASSERT, 10, 0x3c0u + r,
				  (n << 16) | locked_at[n], trace[n][0][0], trace[n][1][0],
				  trace[n][2][0], trace[n][3][0],
				  counts[0], counts[1], counts[2], counts[3]);
		}
		/*
		 * tag 0x380 | rank: passes, b7 history, per dbyte phase 2/3 aa and
		 * the commit; tag 0x390 | rank: dbyte 0 phase-1 aa, b7/b8 != 0 per
		 * phase-2 pass (bits 0..15 / 16..31), phase-1 aa of dbytes 1..3
		 */
		log_words(0, LOG_ID_ASSERT, 6, 0x390u | r, p1[0], b7b8,
			  ((uint32_t)p1[1] << 16) | p1[2], p1[3], b7b8_1);
		log_words(0, LOG_ID_ASSERT, 11, 0x380u | r, (pass << 16) | done,
			  (uint32_t)hist[0] | ((uint32_t)hist[1] << 8) |
			  ((uint32_t)hist[2] << 16) | ((uint32_t)hist[3] << 24),
			  ((uint32_t)p2[0] << 16) | p3[0], cm[0],
			  ((uint32_t)p2[1] << 16) | p3[1], cm[1],
			  ((uint32_t)p2[2] << 16) | p3[2], cm[2],
			  ((uint32_t)p2[3] << 16) | p3[3], cm[3]);
	}

	if (per_unit)
		rxen_channels(c->cs_a, c->cs_b, 0, shift);

	if (!per_unit)
		rxen_teardown(pb, ps, shift);
	return rxen_status(c, locked);

acsm_fail:
	if (per_unit)
		rxen_channels(c->cs_a, c->cs_b, 0, shift);
	log_words(0, LOG_ID_ASSERT, 3, __LINE__, polls, csr_rd(0x20021u));
	return TRAIN_FAIL;
}

/**
 * Run RxEn: mode 0 on K3 (``MR20_A0[1:0] != 0``); otherwise the older mode
 * ``0x10`` sweep of ``0x01<d><l>aa`` per lane with the ``P0`` burst.
 *
 * Args:
 *     c: Training context.
 *
 * Returns:
 *     ``TRAIN_FAIL`` on an ACSM error; mode 0 returns ``TRAIN_PARTIAL`` when a
 *     required dbyte did not lock; else ``TRAIN_OK``.
 */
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

	if (mb_rd8(MB_MR20_A0) & 3u)
		return rxen_mode0(c, pb, ps, shift);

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
