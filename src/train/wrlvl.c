// SPDX-License-Identifier: GPL-2.0-or-later
/* Copyright (C) 2026 Thalles Campagnani */
/*
 * WrLvl (SequenceCtrl[1]) — WCK2CK leveling, docsClean/07 6c727d2: per
 * unit (ChA R0, ChA R1, ChB R0, ChB R1) channel gating, save, sync burst,
 * DQ-feedback routing, MR18 | 0x80, 19-entry table, Part A (MR18 = 0xcd,
 * hardware fine tracking of 0x01<d>0aa), Part B (coarse, falling edge of
 * b7), commit to 0x01<d>02a + rank, epilogue (routing off, MR18 back,
 * CAS(WS_OFF), broadcast restore, both channels).
 *
 * The Part A (30 slots) and Part B (378 slots) bursts are those of
 * docsClean 2137261 (acsm_wrlvl_a_slot(), acsm_wrlvl_b_slot()); see the
 * reading of the listing in acsm.h (question AH1).
 */
#include <stdint.h>
#include "common/log.h"
#include "common/msgblk.h"
#include "hal/mmio.h"
#include "hal/timer.h"
#include "train/acsm.h"
#include "train/devinit_calc.h"
#include "train/train.h"

#define DB_CSR(pb, d, l, xx) \
	(0x10000u | (pb) | ((uint32_t)(d) << 12) | ((uint32_t)(l) << 8) | (xx))

/* the 15 saved CSRs (docsClean 2137261; 0x02003f twice; + ps where banked) */
static const uint32_t wl_saved[15] = {
	0x10097u, 0x10093u, 0x10005u, 0x1008bu, 0x10095u, 0x20074u, 0x20057u,
	0x2002au, 0x2003fu, 0x2003fu, 0x20041u, 0x20037u, 0x2003du, 0x2003eu,
	0x70011u,
};
/* entries that take the pstate offset */
#define WL_BANKED	((1u << 2) | (1u << 8) | (1u << 9) | (1u << 10) | (1u << 11) | \
			 (1u << 12) | (1u << 13))

static uint32_t wl_idx(unsigned int i, uint8_t ps)
{
	return wl_saved[i] + ((WL_BANKED >> i) & 1u ? ps : 0u);
}

static void wl_sticky_clear_init(uint32_t pb)
{
	static const uint16_t seq[5] = { 0x0000, 0x01ff, 0x03ff, 0x01ff, 0x0000 };
	unsigned int i;

	for (i = 0; i < 5; i++)
		csr_wr(DB_CSR(pb, 0xf, 0, 0xbb), seq[i]);
}

static void wl_commit_triad(void)
{
	csr_wr(0x20028u, 1);
	csr_wr(0x2f0a5u, 1);
	csr_wr(0x2f077u, 0);
}

static void wl_pulse(uint32_t idx)
{
	csr_wr(idx, 1);
	csr_wr(idx, 0);
}

static int wl_sync(uint8_t ps, uint8_t shift, unsigned int cs, uint32_t *polls)
{
	uint16_t sb[ACSM_WRLVL_SYNC_SLOTS][4];

	acsm_pack_wrlvl_sync(cs, sb);
	if (acsm_load_slots(ps, 0, &sb[0][0], ACSM_WRLVL_SYNC_SLOTS))
		return -1;
	return acsm_run_oneshot(ps, 0, ACSM_WRLVL_SYNC_SLOTS - 1u, 0, shift, polls);
}

enum train_status stage_wrlvl(struct train_ctx *c)
{
	static const uint8_t ma18 = 18;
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

	/* ChA R0, ChA R1, ChB R0, ChB R1; each unit saves and restores (6c727d2) */
	for (ch = 0; ch < 2; ch++)
	for (r = 0; r < 2; r++) {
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

		/* sync burst, DQ-feedback routing, stage routing */
		if (wl_sync(ps, shift, cs, &polls))
			goto acsm_fail;
		timer_delay_ticks(400);			/* >= 5 ns */
		csr_wr(DB_CSR(pb, 0xf, 0, 0x8b), 0);
		csr_wr(DB_CSR(pb, 0xf, 0, 0x89), 0x00ff);
		csr_wr(DB_CSR(pb, 0xf, 0, 0x8a), 0x00ff);
		csr_wr(DB_CSR(pb, 0xf, 0, 0x05) + ps, 1);
		csr_wr(DB_CSR(pb, 0xf, 0, 0x94), 0);
		csr_wr(DB_CSR(pb, 0xf, 0, 0x0b) + ps, 2);
		csr_wr(0x20041u + ps, 1);
		csr_wr(0x2002au, 1);
		csr_wr(0x2003fu + ps, (uint16_t)((saved[8] & 0x003fu) | (ratio == 2 ? 0x0800u : 0x1000u)));
		csr_wr(DB_CSR(pb, 0xf, 0, 0x93), 0x0200);
		csr_wr(DB_CSR(pb, 0xf, 0, 0x05), 1);
		/* WCK always on before Part A */
		if (acsm_mrw_burst(ps, shift, cs, &ma18, &mr18_wck, 1, &polls))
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
		if (acsm_mrw_burst(ps, shift, cs, &ma18, &mr18_lvl, 1, &polls))
			goto acsm_fail;
		if (acsm_load_gen(ps, 0, ACSM_WRLVL_A_SLOTS, acsm_wrlvl_a_slot, cs))
			goto acsm_fail;
		csr_wr(DB_CSR(pb, 0xf, 0, 0xa7), 0x6300);
		if (acsm_run_oneshot(ps, 0, ACSM_WRLVL_A_SLOTS - 1u, 8, shift, &polls))
			goto acsm_fail;
		csr_wr(DB_CSR(pb, 0xf, 0, 0xa7), 0x0300);
		/* tag 0x3c0 | ch << 1 | rank: Part A aa of dbytes 0..3 after the first one-shot */
		log_words(0, LOG_ID_ASSERT, 5, 0x3c0u | (ch << 1) | r, csr_rd(DB_CSR(pb, 0, 0, 0xaa)),
			  csr_rd(DB_CSR(pb, 1, 0, 0xaa)), csr_rd(DB_CSR(pb, 2, 0, 0xaa)),
			  csr_rd(DB_CSR(pb, 3, 0, 0xaa)));
		for (it = 0; it < 10; it++)
			if (acsm_run_oneshot(ps, 0, ACSM_WRLVL_A_SLOTS - 1u, rep_a, shift, &polls))
				goto acsm_fail;
		if (acsm_mrw_burst(ps, shift, cs, &ma18, &mr18_wck, 1, &polls))
			goto acsm_fail;
		for (d = d0; d < d1; d++) {
			pa[d] = csr_rd(DB_CSR(pb, d, 0, 0xaa));
			csr_wr(DB_CSR(pb, d, 0, 0x2au + r), pa[d]);
		}
		csr_wr(DB_CSR(pb, 0xf, 0, 0xa7), 0);

		/* Part B setup */
		for (d = d0; d < d1; d++) {
			x[d] = (uint16_t)(pa[d] + 0x20u);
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
		if (wl_sync(ps, shift, cs, &polls))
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
		for (it = 0; it < 11 && (lock & want) != want; it++) {
			if (acsm_run_oneshot(ps, 0, ACSM_WRLVL_B_SLOTS - 1u, 0, shift, &polls))
				goto acsm_fail;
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
				} else if (((x[d] >> 6) & 0x1fu) < 21u) {
					x[d] = (uint16_t)(x[d] + 0x80u);
					csr_wr(DB_CSR(pb, d, 0xf, 0x2au + r), x[d]);
				}
			}
			wl_commit_triad();
			csr_wr(DB_CSR(pb, 0xf, 0, 0xbb), 0x03ff);
			csr_wr(DB_CSR(pb, 0xf, 0, 0xbb), 0);
			wl_pulse(0x20079u);
		}

		/* commit */
		csr_wr(0x20044u, s44);
		csr_wr(0x20042u, s42);
		t7a = csr_rd(0x2007au);
		t7e = csr_rd(0x2007eu);
		csr_wr(0x2007eu, (uint16_t)(t7e & 0xff33u));
		csr_wr(0x2007au, (uint16_t)(t7a | 0x00ccu));
		csr_wr(0x20042u, 0);
		csr_wr(0x20044u, 0);
		timer_delay_us(11);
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
		if (acsm_mrw_burst(ps, shift, cs, &ma18, &mr18, 1, &polls))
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
	return TRAIN_OK;

acsm_fail:
	log_words(0, LOG_ID_ASSERT, 3, __LINE__, polls, csr_rd(0x20021u));
	return TRAIN_FAIL;
}
