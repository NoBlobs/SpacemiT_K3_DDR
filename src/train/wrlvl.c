// SPDX-License-Identifier: GPL-2.0-or-later
/* Copyright (C) 2026 Thalles Campagnani */
/**
 * WrLvl (``SequenceCtrl[1]``): WCK2CK leveling, per
 * ``docsClean/appendix-wrlvl-rdc`` (``5abb35f``).
 *
 * Each present channel and rank (a "unit") is leveled on its own, with the
 * other channel masked: save 15 CSRs, sync burst, DQ-feedback routing,
 * ``MR18 | 0x80``, the 19-entry table, Part A (``MR18 | 0xc8``, hardware
 * fine tracking of ``0x01<d>0aa``), Part B (coarse search for the falling
 * edge of ``b7``), commit to ``0x01<d>0<0x2a+rank>``, then the epilogue
 * (routing off, ``MR18`` back, ``CAS(WS_OFF)``, broadcast restore). Several
 * arrays keep diagnostic samples that are streamed after all units, so the
 * mailbox does not disturb the timing (experiments 044, 050, 051).
 */
/**/
#include <stdint.h>
#include "common/log.h"
#include "common/msgblk.h"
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

/** The 15 CSRs saved and restored by every unit (``docsClean`` ``2137261``; ``0x02003f`` twice). */
static const uint32_t wl_saved[15] = {
	0x10097u, 0x10093u, 0x10005u, 0x1008bu, 0x10095u, 0x20074u, 0x20057u,
	0x2002au, 0x2003fu, 0x2003fu, 0x20041u, 0x20037u, 0x2003du, 0x2003eu,
	0x70011u,
};
/** Entries of :c:data:`wl_saved` that take the pstate offset. */
#define WL_BANKED	((1u << 2) | (1u << 8) | (1u << 9) | (1u << 10) | (1u << 11) | \
			 (1u << 12) | (1u << 13))

/**
 * CSR index of a saved entry, with the pstate offset where banked.
 *
 * Args:
 *     i: Entry of :c:data:`wl_saved`.
 *     ps: Pstate offset.
 *
 * Returns:
 *     The CSR index.
 */
static uint32_t wl_idx(unsigned int i, uint8_t ps)
{
	return wl_saved[i] + ((WL_BANKED >> i) & 1u ? ps : 0u);
}

/**
 * The 5-write sticky clear of ``0x01f0bb`` (``0 -> 0x1ff -> 0x3ff -> 0x1ff -> 0``).
 *
 * Args:
 *     pb: Pstate bank offset.
 */
static void wl_sticky_clear_init(uint32_t pb)
{
	static const uint16_t seq[5] = { 0x0000, 0x01ff, 0x03ff, 0x01ff, 0x0000 };
	unsigned int i;

	for (i = 0; i < 5; i++)
		csr_wr(DB_CSR(pb, 0xf, 0, 0xbb), seq[i]);
}

/**
 * Commit triad for the delay CSRs: ``0x20028 = 1``, ``0x2f0a5 = 1``, ``0x2f077 = 0``.
 */
static void wl_commit_triad(void)
{
	csr_wr(0x20028u, 1);
	csr_wr(0x2f0a5u, 1);
	csr_wr(0x2f077u, 0);
}

/**
 * Pulse a CSR ``1 -> 0``.
 *
 * Args:
 *     idx: CSR index.
 */
static void wl_pulse(uint32_t idx)
{
	csr_wr(idx, 1);
	csr_wr(idx, 0);
}

/** Experiment 044: CSR samples per phase and unit, streamed after all units. */
static uint16_t snapshots[3][4][9];

/**
 * Record routing and clock CSRs of a unit at a phase (experiment 044).
 *
 * Args:
 *     phase: 0 before the opening sync, 1 before Part A, 2 before Part B.
 *     cs: Chip-select mask (1 or 2).
 *     ch: Channel.
 *     ps: Pstate offset.
 */
static void wl_sample(unsigned int phase, unsigned int cs, unsigned int ch, uint8_t ps)
{
	uint16_t *v = snapshots[phase][2 * ch + cs - 1];

	v[0] = csr_rd(0x1000au);
	v[1] = csr_rd(0x2003du + ps);
	v[2] = csr_rd(0x2003eu + ps);
	v[3] = csr_rd(0x2003fu + ps);
	v[4] = csr_rd(0x20041u + ps);
	v[5] = csr_rd(0x20042u);
	v[6] = csr_rd(0x20044u);
	v[7] = csr_rd(0x70060u);
	v[8] = csr_rd(0x70065u);
}

/** Experiment 050: lane-0 comparator CSRs around the first Part B one-shot, before the sticky clear. */
static uint16_t cmp_state[2][4][9];

/**
 * Record the lane-0 comparator CSRs of every dbyte (experiment 050).
 *
 * Args:
 *     pb: Pstate bank offset.
 *     phase: 0 before the first Part B one-shot, 1 after it.
 */
static void wl_cmp_sample(uint32_t pb, unsigned int phase)
{
	static const uint8_t offsets[] = { 0xb5, 0xb9, 0xba, 0xbe, 0xbf,
					   0xb7, 0xb8, 0xbc, 0xbd };

	for (unsigned int d = 0; d < 4; d++)
		for (unsigned int j = 0; j < sizeof(offsets); j++)
			cmp_state[phase][d][j] = csr_rd(DB_CSR(pb, d, 0, offsets[j]));
}

/**
 * Load and run the 12-slot sync burst.
 *
 * Args:
 *     opening_ch: Channel to sample before the run (:c:func:`wl_sample`
 *         phase 0), or -1 for none.
 *     ps: Pstate offset.
 *     shift: From :c:func:`delay_shift`.
 *     cs: Chip-select mask (1 or 2).
 *     polls: Receives the number of done polls.
 *
 * Returns:
 *     0, or -1 on a write mismatch or timeout.
 */
static int wl_sync(int opening_ch, uint8_t ps, uint8_t shift, unsigned int cs, uint32_t *polls)
{
	uint16_t sb[ACSM_WRLVL_SYNC_SLOTS][4];

	acsm_pack_wrlvl_sync(cs, sb);
	if (acsm_load_slots(ps, 0, &sb[0][0], ACSM_WRLVL_SYNC_SLOTS))
		return -1;
	if (opening_ch >= 0)
		wl_sample(0, cs, opening_ch, ps);
	return acsm_run_oneshot(ps, 0, ACSM_WRLVL_SYNC_SLOTS - 1u, 0, shift, polls);
}

/**
 * Send one WrLvl ``MR18`` MRW (NOP, MRW pair, inter-MRW NOP).
 *
 * Args:
 *     ps: Pstate offset.
 *     shift: From :c:func:`delay_shift`.
 *     cs: Chip-select mask.
 *     op: ``MR18`` value.
 *     closing: Non-zero for the closing MRW (phase marker).
 *     polls: Receives the number of done polls.
 *
 * Returns:
 *     0, or -1 on a write mismatch or timeout.
 */
static int wl_mr18(uint8_t ps, uint8_t shift, unsigned int cs, uint8_t op,
		   int closing, uint32_t *polls)
{
	uint16_t buf[24];

	acsm_pack_nop(0, buf);
	acsm_wrlvl_mr18(cs, op, closing, buf + 8);
	acsm_pack_nop(acsm_nop_count(17, 8), buf + 16);
	if (acsm_load_slots(ps, 0, buf, 6))
		return -1;
	return acsm_run_oneshot(ps, 0, 5, 0, shift, polls);
}

/**
 * Run WrLvl on every present channel and rank.
 *
 * Args:
 *     c: Training context.
 *
 * Returns:
 *     ``TRAIN_FAIL`` on an ACSM error, ``TRAIN_PARTIAL`` when a dbyte did not
 *     lock in Part B, else ``TRAIN_OK``.
 */
enum train_status stage_wrlvl(struct train_ctx *c)
{
	enum train_status status = TRAIN_OK;
	int first_unit = 1;
	uint32_t pb = (c->pstate & 0x80u) ? 0u : (((uint32_t)c->pstate & 1u) << 20);
	uint8_t ps = c->pstate & 0x0fu;
	uint8_t shift = delay_shift(csr_rd(0xc0080u));
	uint8_t ratio = MB_GET(DfiFreqRatio);
	uint16_t mod = (uint16_t)((ratio ? ratio : 4u) << 6);
	uint16_t rep_a = (MB_GET(MsgMisc) & 0x04u) ? 0 :
			 (uint16_t)((ratio * 64u + 6u) > 0xffu ? 0xffu : ratio * 64u + 6u);
	uint16_t saved[15];
	uint32_t polls = 0;
	unsigned int i, r, d, it, ch;

	/* docsClean/appendix-wrlvl-rdc: A0, B0, A1, B1. */
	for (r = 0; r < 2; r++)
	for (ch = 0; ch < 2; ch++) {
		unsigned int cs = 1u << r, lock = 0, d0 = 2u * ch, d1 = d0 + 2u;
		unsigned int want = 3u << d0;
		uint16_t pa[4] = { 0, 0, 0, 0 }, x[4] = { 0, 0, 0, 0 };
		uint16_t hist[4] = { 0, 0, 0, 0 }, lk[4] = { 0, 0, 0, 0 };
		uint16_t s42, s44, t7a, t7e;
		uint8_t mr18 = mb_rd8(MB_MR18_A0 + 2u * ch + r);	/* A0, A1, B0, B1 */
		uint8_t mr18_wck = (uint8_t)(mr18 | 0x80u);
		uint8_t mr18_lvl = (uint8_t)(mr18 | 0x80u | 0x48u);

		if (!((ch ? c->cs_b : c->cs_a) & cs))
			continue;
		/* channel gating: 0x02007a masks the other channel */
		csr_wr(0x20072u, ch ? 0 : c->cs_a);
		csr_wr(0x20073u, ch ? c->cs_b : 0);
		csr_wr(0x2007eu, 0);
		csr_wr(0x2007au, ch ? 0x000fu : 0x00f0u);
		for (d = 0; d < 4; d++)
			if (d < d0 || d >= d1)
				csr_wr(DB_CSR(pb, d, 0xf, 0xb5), 0);
		csr_wr(0x2f0a0u, 1);
		acsm_delay_dfi_clks(32, shift);
		csr_wr(0x2f0a0u, 0);
		csr_wr(0x200a3u, 1);
		acsm_delay_dfi_clks(0x20, shift);
		csr_wr(0x200a3u, 0);

		for (i = 0; i < 15; i++)
			saved[i] = csr_rd(wl_idx(i, ps));
		csr_wr(0x70011u, 0);
		csr_wr(DB_CSR(pb, 0xf, 0, 0x97), 0);
		csr_wr(DB_CSR(pb, 0xf, 0, 0xb0), 0x0008);
		csr_wr(DB_CSR(pb, 0xf, 0, 0xb1), 0x0040);
		csr_wr(0x2f057u, 0x00aa);

		/* Match the opening sync state observed in 5abb35f. */
		if (first_unit) {
			csr_wr(0x20042u, 0);
			csr_wr(0x20044u, 0);
			first_unit = 0;
		}
		/* sync burst, DQ-feedback routing, stage routing */
		if (wl_sync(ch, ps, shift, cs, &polls))
			goto acsm_fail;
		acsm_delay_dfi_clks(5, shift);
		timer_delay_ticks(2);
		csr_wr(DB_CSR(pb, 0xf, 0, 0x8a), 0x00ff);
		csr_wr(DB_CSR(pb, 0xf, 0, 0x89), 0x00ff);
		csr_wr(DB_CSR(pb, 0xf, 0, 0x8b), 0);
		csr_wr(DB_CSR(pb, 0xf, 0, 0x0a), 0);
		csr_wr(DB_CSR(pb, 0xf, 0, 0x05) + ps, 1);
		csr_wr(DB_CSR(pb, 0xf, 0, 0x94), 0);
		csr_wr(DB_CSR(pb, 0xf, 0, 0x0b) + ps, 2);
		csr_wr(0x20041u + ps, 1);
		csr_wr(0x2002au, 1);
		/* appendix-wrlvl-rdc: low six bits come from 20037. */
		csr_wr(0x2003fu + ps, (uint16_t)((csr_rd(0x20037u + ps) & 0x003fu) | (ratio == 2 ? 0x0800u : 0x1000u)));
		csr_wr(DB_CSR(pb, 0xf, 0, 0x93), 0x0200);
		csr_wr(DB_CSR(pb, 0xf, 0, 0x05), 1);
		/* WCK always on before Part A */
		if (wl_mr18(ps, shift, cs, mr18_wck, 0, &polls))
			goto acsm_fail;
		timer_delay_us(20);

		/* 19-entry table */
		csr_wr(DB_CSR(pb, 0xf, 0xf, 0xb5), 0);
		csr_wr(DB_CSR(pb, 0xf, 0, 0xb5), 1);
		csr_wr(DB_CSR(pb, 0xf, 4, 0xb5), 1);
		csr_wr(DB_CSR(pb, 0xf, 0, 0xb3), 0);
		csr_wr(DB_CSR(pb, 0xf, 0, 0xb4), 0);
		csr_wr(DB_CSR(pb, 0xf, 0, 0xb9), 1);
		csr_wr(DB_CSR(pb, 0xf, 0, 0xba), 1);
		csr_wr(DB_CSR(pb, 0xf, 0, 0xb1), 0x0002);
		csr_wr(0x7f060u, 0x0001);
		csr_wr(0x7f065u, 0x01ff);
		for (i = 0x28; i <= 0x2b; i++)
			csr_wr(0x7ff00u | i, 0xffff);
		csr_wr(DB_CSR(pb, 0xf, 0xf, 0xbe), 0);
		csr_wr(DB_CSR(pb, 0xf, 0, 0xbe), 0x0001);
		csr_wr(DB_CSR(pb, 0xf, 4, 0xbe), 0x0010);
		csr_wr(DB_CSR(pb, 0xf, 0xf, 0xaa), (uint16_t)((ratio == 4 ? 8u : 4u) << 10));
		csr_wr(DB_CSR(pb, 0xf, 0, 0xa7), 0x0300);
		wl_sticky_clear_init(pb);
		for (d = 0; d < 4; d++)
			if (d < d0 || d >= d1)
				csr_wr(DB_CSR(pb, d, 0xf, 0xb5), 0);

		/* Part A: MR18 = 0xcd, hardware fine tracking of 0aa */
		if (wl_mr18(ps, shift, cs, mr18_lvl, 0, &polls))
			goto acsm_fail;
		if (acsm_load_gen(ps, 0, ACSM_WRLVL_A_SLOTS, acsm_wrlvl_a_slot, cs))
			goto acsm_fail;
		csr_wr(DB_CSR(pb, 0xf, 0, 0xa7), 0x6300);
		wl_sample(1, cs, ch, ps);
		if (acsm_run_oneshot(ps, 0, ACSM_WRLVL_A_SLOTS - 1u, 8, shift, &polls))
			goto acsm_fail;
		csr_wr(DB_CSR(pb, 0xf, 0, 0xa7), 0x0300);
		/* tag 0x3c0 | ch << 1 | rank: Part A aa of dbytes 0..3 after the first one-shot */
		log_words(0, LOG_ID_ASSERT, 5, 0x3c0u | (ch << 1) | r, csr_rd(DB_CSR(pb, 0, 0, 0xaa)),
			  csr_rd(DB_CSR(pb, 1, 0, 0xaa)), csr_rd(DB_CSR(pb, 2, 0, 0xaa)),
			  csr_rd(DB_CSR(pb, 3, 0, 0xaa)));
		for (it = 0; it < 10; it++) {
			wl_sample(1, cs, ch, ps);
			if (acsm_run_oneshot(ps, 0, ACSM_WRLVL_A_SLOTS - 1u, rep_a, shift, &polls))
				goto acsm_fail;
		}
		if (wl_mr18(ps, shift, cs, mr18_wck, 0, &polls))
			goto acsm_fail;
		for (d = d0; d < d1; d++) {
			pa[d] = csr_rd(DB_CSR(pb, d, 0, 0xaa));
			csr_wr(DB_CSR(pb, d, 0, 0x2au + r), wrlvl_delay(pa[d]));
		}
		csr_wr(DB_CSR(pb, 0xf, 0, 0xa7), 0);

		/* Part B setup */
		for (d = d0; d < d1; d++) {
			x[d] = wrlvl_b_seed(pa[d]);
			csr_wr(DB_CSR(pb, d, 0xf, 0x2au + r), x[d]);
		}
		wl_pulse(0x20079u);
		t7a = csr_rd(0x2007au);
		t7e = csr_rd(0x2007eu);
		csr_wr(0x2007eu, 0);
		csr_wr(0x2007au, 0x00ff);
		csr_wr(0x20042u, (uint16_t)(clk_mult(c->freq, ratio) | 0x0100u));
		csr_wr(0x20044u, ratio == 2 ? 3 : 2);
		timer_delay_us(11);
		csr_wr(0x2007au, t7a);
		csr_wr(0x2007eu, t7e);
		if (wl_sync(-1, ps, shift, cs, &polls))
			goto acsm_fail;
		s44 = csr_rd(0x20044u);
		s42 = csr_rd(0x20042u);
		csr_wr(0x20044u, ratio == 2 ? 3 : 2);
		csr_wr(0x2003du + ps, ratio == 2 ? 0x0201 : 0x0402);
		csr_wr(0x2003eu + ps, ratio == 2 ? 0x0201 : 0x0402);
		csr_wr(0x20042u, (uint16_t)(s42 | 0x0080u));
		for (d = d0; d < d1; d++) {
			x[d] = (uint16_t)(x[d] % mod);
			csr_wr(DB_CSR(pb, d, 0xf, 0x2au + r), x[d]);
		}
		wl_commit_triad();
		wl_pulse(0x20079u);
		/* Part B comparator arming (2505e39) */
		csr_wr(DB_CSR(pb, 0xf, 0, 0xb9), 0xffff);
		csr_wr(DB_CSR(pb, 0xf, 0, 0xba), 0xffff);
		csr_wr(DB_CSR(pb, 0xf, 0xf, 0xb5), 0);
		for (d = d0; d < d1; d++)
			csr_wr(DB_CSR(pb, d, 0xf, 0xb5), 1);
		csr_wr(0x7f060u, 0x0001);
		csr_wr(DB_CSR(pb, 0xf, 0xf, 0xbe), 0);
		csr_wr(DB_CSR(pb, 0xf, 0xf, 0xbf), 0);
		wl_sticky_clear_init(pb);
		wl_pulse(0x20079u);

		/* Part B: coarse, lock on b7 != 0 -> b7 == 0 */
		if (acsm_load_gen(ps, 0, ACSM_WRLVL_B_SLOTS, acsm_wrlvl_b_slot, cs))
			goto acsm_fail;
		wl_sample(2, cs, ch, ps);
		/* Experiment 051: requested delay / lane-0 readback before launch. */
		enum { max_steps = 11 };
		static uint32_t delays[max_steps][2];

		wl_cmp_sample(pb, 0);
		for (it = 0; it < max_steps && (lock & want) != want; it++) {
			for (d = d0; d < d1; d++)
				delays[it][d - d0] = ((uint32_t)x[d] << 16) |
					csr_rd(DB_CSR(pb, d, 0, 0x2au + r));
			if (acsm_run_oneshot(ps, 0, ACSM_WRLVL_B_SLOTS - 1u, 0, shift, &polls))
				goto acsm_fail;
			if (!it)
				wl_cmp_sample(pb, 1);
			/* tag 0x3b0 | ch << 1 | rank: step, polls, raw b7/b8 lane 0 of dbytes 0..3 */
			log_words(0, LOG_ID_ASSERT, 6, 0x3b0u | (ch << 1) | r, (it << 16) | (polls & 0xffffu),
				  ((uint32_t)csr_rd(DB_CSR(pb, 0, 0, 0xb7)) << 16) | csr_rd(DB_CSR(pb, 0, 0, 0xb8)),
				  ((uint32_t)csr_rd(DB_CSR(pb, 1, 0, 0xb7)) << 16) | csr_rd(DB_CSR(pb, 1, 0, 0xb8)),
				  ((uint32_t)csr_rd(DB_CSR(pb, 2, 0, 0xb7)) << 16) | csr_rd(DB_CSR(pb, 2, 0, 0xb8)),
				  ((uint32_t)csr_rd(DB_CSR(pb, 3, 0, 0xb7)) << 16) | csr_rd(DB_CSR(pb, 3, 0, 0xb8)));
			for (d = d0; d < d1; d++) {
				int b7 = csr_rd(DB_CSR(pb, d, 0, 0xb7)) != 0;

				hist[d] |= (uint16_t)(b7 << it);
				if (lock & (1u << d))
					continue;
				if (it && (hist[d] & (1u << (it - 1))) && !b7) {
					lock |= 1u << d;
					lk[d] = (uint16_t)it;
				} else if (it + 1 < max_steps && ((x[d] >> 6) & 0x1fu) < 21u) {
					x[d] = (uint16_t)(x[d] + 0x80u);
					csr_wr(DB_CSR(pb, d, 0xf, 0x2au + r), x[d]);
				}
			}
			wl_commit_triad();
			wl_sticky_clear_init(pb);
			wl_pulse(0x20079u);
		}

		for (i = 0; i < it; i++)
			log_words(0, LOG_ID_ASSERT, 4, 0x3f0u + 2*ch + r, i,
				  delays[i][0], delays[i][1]);
		for (i = 0; i < 2; i++)
		for (d = 0; d < 4; d++) {
			const uint16_t *v = cmp_state[i][d];

			log_words(0, LOG_ID_ASSERT, 11, 0x3e0u + 4*i + 2*ch + r, d,
				  v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7], v[8]);
		}
		if ((lock & want) != want)
			status = TRAIN_PARTIAL;

		/* commit */
		csr_wr(0x20044u, s44);
		csr_wr(0x20042u, s42);
		t7a = csr_rd(0x2007au);
		t7e = csr_rd(0x2007eu);
		csr_wr(0x2007eu, (uint16_t)(t7e & 0xff33u));
		csr_wr(0x2007au, (uint16_t)(t7a | 0x00ccu));
		csr_wr(0x20042u, 0);
		csr_wr(0x20044u, 0);
		timer_delay_ticks(5); /* appendix-wrlvl-rdc: 11000 ps */
		csr_wr(0x2007au, t7a);
		csr_wr(0x2007eu, t7e);
		for (d = d0; d < d1; d++) {
			x[d] = x[d] >= 0x20u ? (uint16_t)(x[d] - 0x20u) : 0;
			csr_wr(DB_CSR(pb, d, 0xf, 0x2au + r), x[d]);
		}
		wl_commit_triad();
		/* tag 0x3a0 | ch << 1 | rank: lock mask, per dbyte Part A aa / final, b7 history / lock step */
		log_words(0, LOG_ID_ASSERT, 10, 0x3a0u | (ch << 1) | r, lock,
			  ((uint32_t)pa[0] << 16) | x[0], ((uint32_t)hist[0] << 16) | lk[0],
			  ((uint32_t)pa[1] << 16) | x[1], ((uint32_t)hist[1] << 16) | lk[1],
			  ((uint32_t)pa[2] << 16) | x[2], ((uint32_t)hist[2] << 16) | lk[2],
			  ((uint32_t)pa[3] << 16) | x[3], ((uint32_t)hist[3] << 16) | lk[3]);

		/* epilogue: DQ-feedback routing off */
		csr_wr(DB_CSR(pb, 0xf, 0, 0x0b) + ps, 0);
		csr_wr(DB_CSR(pb, 0xf, 0, 0x05) + ps, 0);
		csr_wr(DB_CSR(pb, 0xf, 0, 0x94), 0);
		acsm_delay_dfi_clks(20, shift);
		csr_wr(DB_CSR(pb, 0xf, 0, 0x0a), 1);
		csr_wr(DB_CSR(pb, 0xf, 0, 0x8a), 0);
		csr_wr(DB_CSR(pb, 0xf, 0, 0x89), 0);
		csr_wr(DB_CSR(pb, 0xf, 0, 0x8c), 0);
		csr_wr(DB_CSR(pb, 0xf, 0, 0x8d), 0);
		csr_wr(DB_CSR(pb, 0xf, 0, 0xb0), 0);
		csr_wr(DB_CSR(pb, 0xf, 0, 0xb1), 0);
		csr_wr(0x20022u + ps, 0);
		csr_wr(0x20023u + ps, 0);
		/* DRAM MR18 back to the shadow, then CAS(WS_OFF) */
		if (wl_mr18(ps, shift, cs, mr18, 1, &polls))
			goto acsm_fail;
		timer_delay_us(20);
		{
			uint16_t cb[2][4] = {
				{ (uint16_t)((cs << 14) | 0x007cu), 0, 0, 0 },
				{ (uint16_t)(cs << 14), 0, 0x0001u, 0 },
			};

			if (acsm_load_slots(ps, 0, &cb[0][0], 2) ||
			    acsm_run_oneshot(ps, 0, 1, 0, shift, &polls))
				goto acsm_fail;
		}
		if (wl_sync(-1, ps, shift, cs, &polls))
			goto acsm_fail;
		wl_pulse(0x20079u);
		wl_pulse(0x2f0a0u);
		for (i = 15; i-- > 0;)
			csr_wr(wl_idx(i, ps) | 0xf000u, saved[i]);
		/* both channels again */
		csr_wr(0x20072u, c->cs_a);
		csr_wr(0x20073u, c->cs_b);
		csr_wr(0x2007au, 0);
		csr_wr(0x2007eu, 0);
	}
	csr_wr(0x20042u, 0);
	csr_wr(0x20044u, 0);
	if (MB_GET(EnCustomSettings)) {
		uint16_t se0 = MB_GET(LS_TxImpedanceSE0);
		uint16_t se1 = MB_GET(LS_TxImpedanceSE1);

		for (d = 0; d < 2; d++) {
			csr_wr(0x30040u | (d << 12), se0);
			csr_wr(0x30041u | (d << 12), se1);
		}
	}
	for (i = 0; i < 3; i++)
	for (d = 0; d < 4; d++) {
		const uint16_t *v = snapshots[i][d];

		if ((d < 2 ? c->cs_a : c->cs_b) & (1u << (d & 1)))
			log_words(0, LOG_ID_ASSERT, 10, 0x3d0u + 4*i + d,
				  v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7], v[8]);
	}
	return status;

acsm_fail:
	log_words(0, LOG_ID_ASSERT, 3, __LINE__, polls, csr_rd(0x20021u));
	return TRAIN_FAIL;
}
