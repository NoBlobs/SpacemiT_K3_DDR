/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Copyright (C) 2026 Thalles Campagnani */
/*
 * ACSM (Address/Command State Machine) pure descriptor/SRAM encoders and
 * hardware sequencer interface (docsClean/appendix-acsm-encoding.md).
 */
#ifndef TRAIN_ACSM_H
#define TRAIN_ACSM_H

#include <stdint.h>
#include "train/devinit_calc.h"

#define ACSM_SRAM_ARC		0x90082000u
#define ACSM_BURST_ENTRY	200u
#define ACSM_POLL_MAX		25000u

/* Pure S0..S7 encoders (host/unit-testable, no MMIO). */
static inline void acsm_pack_srx(uint16_t s[8])
{
	s[0] = 0xc028u;
	s[1] = 0;
	s[2] = 0;
	s[3] = 0x0010u;
	s[4] = s[5] = s[6] = s[7] = 0;
}

static inline void acsm_pack_mrw(unsigned int cs, unsigned int ma,
				 unsigned int op, uint16_t s[8])
{
	s[0] = acsm_mrw1(cs, ma);
	s[1] = s[2] = s[3] = 0;
	s[4] = acsm_mrw2(cs, op);
	s[5] = s[6] = s[7] = 0;
}

static inline void acsm_pack_nop(unsigned int r, uint16_t s[8])
{
	s[0] = s[1] = s[2] = 0;
	s[3] = acsm_nop_hw3(r);
	s[4] = s[5] = s[6] = 0;
	s[7] = acsm_nop_hw7(r);
}

static inline void acsm_pack_pair(const uint16_t hw[8], uint16_t s[8])
{
	s[0] = (uint16_t)(((hw[5] & 3u) << 14) | (hw[3] & 0x007fu) |
			  ((hw[4] & 0x007fu) << 7));
	s[1] = (uint16_t)((hw[7] << 4) | (hw[6] & 0x0003u));
	s[2] = (uint16_t)(hw[7] & 0x1fffu);
	s[3] = (uint16_t)((hw[0] & 1u) << 4);
	s[4] = s[5] = s[6] = s[7] = 0;
}

static inline void acsm_pack_zq_mpc_v1(uint16_t s[48])
{
	unsigned int i;

	acsm_pack_nop(acsm_nop_count(5, 1), &s[0]);
	for (i = 8; i < 16; i++)
		s[i] = 0;
	s[8] = acsm_mpc25_hw0(0x0fu, 0x86u);
	s[11] = acsm_cs_hw3(0x0fu);
	s[12] = acsm_mpc26_hw0(0u, 0x86u);
	s[15] = acsm_cs_hw3(0u);
	acsm_pack_nop(acsm_nop_count(16, 1), &s[16]);
	acsm_pack_nop(acsm_nop_count(16, 1), &s[24]);
	acsm_pack_nop(acsm_nop_count(1, 1), &s[32]);
	acsm_pack_nop(acsm_nop_count(10, 1), &s[40]);
}

/*
 * Pattern = 0 write-then-read burst (20 slots, ACSM entries 200..219).
 * cs: 1 = rank 0, 2 = rank 1, 3 = both.
 */
static inline void acsm_pack_burst_p0(unsigned int cs, uint16_t out[20][4])
{
	static const uint16_t base[20][4] = {
		{ 0x0000, 0x0000, 0x0000, 0x0080 }, { 0x0000, 0x0000, 0x0000, 0x0000 },
		{ 0x0000, 0x0000, 0x0000, 0x2b00 }, { 0x0000, 0x0000, 0x0000, 0x0400 },
		{ 0x8000, 0x0000, 0x0000, 0x0410 }, { 0x801c, 0x00d0, 0x0000, 0x0010 },
		{ 0x8060, 0x0084, 0x0000, 0x7f10 }, { 0x0000, 0x0000, 0x0000, 0x0000 },
		{ 0x8000, 0x0000, 0x0000, 0x0410 }, { 0x0000, 0x0000, 0x0000, 0x0000 },
		{ 0x0000, 0x0000, 0x0000, 0x3f00 }, { 0x0000, 0x0000, 0x0000, 0x0400 },
		{ 0x8000, 0x0000, 0x0000, 0x0410 }, { 0x802c, 0x0d00, 0x0000, 0x0010 },
		{ 0x8020, 0x0803, 0x0000, 0x7f10 }, { 0x0000, 0x0000, 0x0000, 0x0000 },
		{ 0x8000, 0x0000, 0x0000, 0x2e10 }, { 0x0000, 0x0000, 0x0000, 0x0400 },
		{ 0x0000, 0x0000, 0x0000, 0x0500 }, { 0x0000, 0x0000, 0x0000, 0x0000 },
	};
	unsigned int e, k;

	for (e = 0; e < 20; e++) {
		for (k = 0; k < 4; k++) {
			uint16_t v = base[e][k];

			if (k == 0 && (v & 0xc000u))
				v = (uint16_t)((v & 0x3fffu) | ((cs & 3u) << 14));
			out[e][k] = v;
		}
	}
}

/*
 * Pattern in {4, 7} 1D RDC read-calibration burst (10 slots, entries 200..209).
 */
static inline void acsm_pack_burst_1d_rdc(unsigned int cs, uint16_t out[10][4])
{
	uint16_t cs_hi = (uint16_t)((cs & 3u) << 14);
	unsigned int e, k;
	static const uint16_t base[10][4] = {
		{ 0x0000, 0x0000, 0x0000, 0x0080 },
		{ 0x0000, 0x0000, 0x0000, 0x0000 },
		{ 0x0000, 0x0000, 0x0000, 0x2b00 },
		{ 0x0000, 0x0000, 0x0000, 0x0400 },
		{ 0x800c, 0x00d0, 0x0000, 0x0010 },
		{ 0x8050, 0x0080, 0x0000, 0x7f10 },
		{ 0x8000, 0x0000, 0x0000, 0x2e10 },
		{ 0x0000, 0x0000, 0x0000, 0x0400 },
		{ 0x0000, 0x0000, 0x0000, 0x0500 },
		{ 0x0000, 0x0000, 0x0000, 0x0000 },
	};

	for (e = 0; e < 10; e++) {
		for (k = 0; k < 4; k++) {
			uint16_t v = base[e][k];

			if (k == 0 && (v & 0xc000u))
				v = (uint16_t)((v & 0x3fffu) | cs_hi);
			out[e][k] = v;
		}
	}
}

/*
 * WrLvl 3-command DES/NOP sync burst (docsClean/07 2574eaf), 12 slots at
 * DfiFreqRatio = 4: slots 0, 6, 8 set, all others 0. cs = 1 or 2.
 */
#define ACSM_WRLVL_SYNC_SLOTS	12u

static inline void acsm_pack_wrlvl_sync(unsigned int cs, uint16_t out[ACSM_WRLVL_SYNC_SLOTS][4])
{
	uint16_t hi = (uint16_t)((cs & 3u) << 14), s3 = cs == 2u ? 0x0010u : 0u;
	unsigned int e, k;

	for (e = 0; e < ACSM_WRLVL_SYNC_SLOTS; e++)
		for (k = 0; k < 4; k++)
			out[e][k] = 0;
	out[0][0] = hi;
	out[0][1] = 0x4000u;
	out[0][2] = 0x0001u;
	out[0][3] = s3;
	out[6][3] = 0x2b00u;
	out[8][0] = hi;
	out[8][2] = 0x0001u;
	out[8][3] = s3;
}

/* AN9 opening and closing MRWs, ratio 4. MR46 is zero on K3. */
static inline void acsm_rxen_mr_slot(unsigned int e, unsigned int cs, uint8_t mr10, uint8_t mr18,
				      uint16_t o[4])
{
	static const uint8_t ma[] = { 10, 18, 46 };
	unsigned int i = e / 4;
	unsigned int op = i == 0 ? mr10 : i == 1 ? mr18 : 0;

	o[0] = o[1] = o[2] = 0;
	if (e & 2u) {
		o[3] = (e & 1u) ? acsm_nop_hw7(16) : acsm_nop_hw3(16);
		return;
	}
	o[0] = (e & 1u) ? acsm_mrw2(cs, op) : acsm_mrw1(cs, ma[i]);
	o[3] = (cs & 2u) ? 0x10u : 0;
}

/* AN4, K3 ratio 4: each RDC setup MRW needs 32 more DFI clocks.
 * Channel enables are independent of the two-bit descriptor CS. */
static inline void acsm_rdc_mrw_slot(unsigned int e, unsigned int cs, uint16_t o[4])
{
	static const uint8_t ma[] = { 20, 33, 34, 31, 32 };
	static const uint8_t op[] = { 2, 0x36, 0xa5, 0xaa, 0xaa };
	unsigned int i = e / 4;

	o[0] = o[1] = o[2] = o[3] = 0;
	if (e & 2u) {
		o[3] = (e & 1u) ? acsm_nop_hw7(15) : acsm_nop_hw3(15);
		return;
	}
	o[0] = (e & 1u) ? acsm_mrw2(cs, op[i]) : acsm_mrw1(cs, ma[i]);
	o[3] = (cs & 2u) ? 0x10u : 0;
}

/* AN2 reception control: preserve MR20 and spacing, disable inversion. */
static inline void acsm_rdc_zero_slot(unsigned int e, unsigned int cs, uint16_t o[4])
{
	acsm_rdc_mrw_slot(e, cs, o);
	if (e >= 4 && e % 4 == 1)
		o[0] = acsm_mrw2(cs, 0);
}

static inline void acsm_rdc_ones_slot(unsigned int e, unsigned int cs, uint16_t o[4])
{
	acsm_rdc_zero_slot(e, cs, o);
	if (e == 5 || e == 9)
		o[0] = acsm_mrw2(cs, 0xff);
}

/* 1D RDC, slots 200..217, docsClean 5abb35f. Offset 10 is RDC. */
static inline void acsm_rdc_slot(unsigned int e, unsigned int cs, uint16_t o[4])
{
	static const uint16_t rdc[18][4] = {
		[0] = { 0, 0, 0, 0x0080 }, [2] = { 0, 0, 0, 0x2b00 },
		[3] = { 0, 0, 0, 0x0800 }, [4] = { 0x4000, 0, 0, 0x0400 },
		[6] = { 0, 0, 0, 0x2f00 }, [8] = { 0x4000, 0, 0, 0x0400 },
		[9] = { 0x402c, 0x0d00 }, [10] = { 0x4050, 0x0803, 0, 0x7f00 },
		[12] = { 0x4000, 0, 0, 0x2e00 }, [13] = { 0, 0, 0, 0x0400 },
		[14] = { 0, 0, 0, 0x0500 },
	};

	for (unsigned int k = 0; k < 4; k++)
		o[k] = rdc[e][k];
	if (cs == 2 && (o[0] & 0x4000u)) {
		o[0] ^= 0xc000u;
		o[3] |= 0x10u;
	}
}

/* docsClean 5abb35f, 6400 MT/s. Generate one slot at a time to save DMEM. */
#define ACSM_WRLVL_A_SLOTS	26u
#define ACSM_WRLVL_B_SLOTS	376u

/* The fourth WrLvl MRW has a phase marker independent of the OP. */
static inline void acsm_wrlvl_mr18(unsigned int cs, uint8_t op, int closing, uint16_t s[8])
{
	acsm_pack_mrw(cs, 18, op, s);
	s[7] = cs == 2 ? 0x10u : 0;
	s[3] = s[7] | (closing ? 0x400u : 0);
}

/* AN12: convert the tracker before the first lane-0 write. */
static inline uint16_t wrlvl_delay(uint16_t aa)
{
	return ((aa & 0xfc00u) >> 4) | (aa & 0x03ffu);
}

static inline uint16_t wrlvl_b_seed(uint16_t aa)
{
	return wrlvl_delay(aa) + 0x20u;
}

/* AN12 four-slot low-speed MRW, excluding NOPs. */
static inline void acsm_slow_mrw(unsigned int cs, uint8_t ma, uint8_t op, uint16_t s[16])
{
	uint16_t hi = (cs & 3u) << 14;
	uint16_t f = ((op >> 1) & 0x40u) | 8u;

	for (unsigned int i = 0; i < 16; i++)
		s[i] = 0;
	s[0] = hi | 0x2c58;
	s[3] = s[11] = acsm_cs_hw3(cs);
	s[4] = (ma & 0x7fu) * 129u;
	s[8] = hi | (f << 7) | f;
	s[12] = (op & 0x7fu) * 129u;
}

static inline void lpca_mr12(unsigned int cs, uint8_t op, uint16_t s[32])
{
	acsm_pack_nop(4, s);
	acsm_slow_mrw(cs, 12, op, s + 8);
	acsm_pack_nop(5, s + 24);
}

static inline void acsm_wrlvl_a_slot(unsigned int e, unsigned int cs, uint16_t o[4])
{
	static const uint16_t s3[ACSM_WRLVL_A_SLOTS] = {
		[4] = 0x0400, [6] = 0x0400, [8] = 0x5f00, [9] = 0x1000,
		[10] = 0x0400, [12] = 0x6f00, [13] = 0x0800, [14] = 0x1e80,
		[16] = 0x0500, [18] = 0x0400, [20] = 0x6b00,
	};

	o[0] = e == 10;
	o[1] = e == 4 ? 0x4000u : (e == 10 ? 3u : 0u);
	o[2] = 0;
	o[3] = s3[e];
	if (cs == 2u && (e == 4 || e == 6 || e == 14 || e == 18 || e == 22))
		o[3] |= 0x0010u;
}

static inline void acsm_wrlvl_b_slot(unsigned int e, unsigned int cs, uint16_t o[4])
{
	static const uint16_t mrw[4] = { 0x6c58u, 0x4912u, 0x6448u, 0x2448u };
	static const uint16_t s3_98[] = { 0x7f00, 0x2400, 0x7e00, 0x0400, 0x0500, 0 };
	int r1 = cs == 2u, csbit = 0;

	o[0] = o[1] = o[2] = 0;
	o[3] = (e & 1u) ? 0 : 0x0400u;
	if (e == 0 || e == 248 || e == 374) {
		o[3] = 0x7f00u;
	} else if (e == 1 || e == 249 || e == 375) {
		o[3] = 0x2400u;
	} else if (e >= 27 && e <= 90) {
		o[0] = mrw[(e - 27) / 16];
		csbit = e <= 74;
	} else if (e >= 98 && e <= 103) {
		o[3] = s3_98[e - 98];
	} else if (e >= 104 && e <= 231) {
		o[1] = ((e - 104) & 8u) ? 0x1000u : 0x2000u;
		csbit = 1;
	} else if (e >= 232 && e <= 247) {
		switch (e) {
		case 234: o[3] = 0x4f00u; break;
		case 235: o[3] = 0x1400u; break;
		case 236: o[0] = 0x0081u; o[1] = 0x0003u; break;
		case 238: case 242: o[3] = 0x6f00u; break;
		case 239: case 243: o[3] = 0x0800u; break;
		case 240: o[1] = 0x0003u; break;
		case 244: o[3] = 0x1e80u; break;
		case 246: o[3] = 0x0500u; break;
		default: break;
		}
	} else if (e >= 303 && e <= 350) {
		o[0] = mrw[(e - 303) / 16];
		csbit = 1;
	}
	if (r1) {
		if ((o[0] & 0xc000u) == 0x4000u)
			o[0] = (uint16_t)((o[0] & 0x3fffu) | 0x8000u);
		if (csbit)
			o[3] |= 0x0010u;
	}
}

/*
 * RxEn mode 0 slot-0 bursts (docsClean/07 e56f1e7). phase 1: 34 slots
 * (0..33); phase 2: 36 slots (0..35, RDC #3/#4 one slot later). Rank 0 is
 * cs = 1 (S0 0x40xx); rank 1 is cs = 2 (S0 0x80xx) with S3 |= 0x0010 on
 * the CS-asserted slots. Returns the slot count.
 */
#define ACSM_RXEN_SLOTS_MAX	36u

static inline unsigned int acsm_pack_rxen_burst(int phase2, unsigned int cs,
						uint16_t out[ACSM_RXEN_SLOTS_MAX][4])
{
	/* phase 1 slots 10..33 (the tail, shared with phase 2 slots 12..35) */
	static const uint16_t tail[24][4] = {
		{ 0, 0, 0, 0x2e00 }, { 0, 0, 0, 0x0400 }, { 0, 0, 0, 0x0400 }, { 0, 0, 0, 0 },
		{ 0, 0, 0, 0x0500 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0x0480 }, { 0, 0, 0, 0 },
		{ 0, 0, 0, 0x0400 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0x0400 }, { 0, 0, 0, 0 },
		{ 0, 0, 0, 0x2f00 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0x0400 }, { 0, 0, 0, 0 },
		{ 0, 0, 0, 0x0400 }, { 0, 0, 0, 0 }, { 0x407c, 0, 0, 0 }, { 0, 0, 0, 0 },
		{ 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0x4000, 0, 0x0001, 0 }, { 0, 0, 0, 0 },
	};
	static const uint16_t head1[10][4] = {
		{ 0, 0, 0, 0 }, { 0x404c, 0xd000, 0x0001, 0 }, { 0x4050, 0, 0, 0x0400 },
		{ 0, 0, 0, 0 }, { 0x4050, 0, 0, 0x0400 }, { 0, 0, 0, 0 },
		{ 0x4050, 0x0003, 0, 0x0400 }, { 0, 0, 0, 0 }, { 0x4050, 0, 0, 0x0400 },
		{ 0, 0, 0, 0 },
	};
	static const uint16_t head2[12][4] = {
		{ 0, 0, 0, 0 }, { 0x404c, 0xd000, 0x0001, 0 }, { 0x4050, 0, 0, 0x0400 },
		{ 0, 0, 0, 0 }, { 0x4050, 0, 0, 0x0400 }, { 0, 0, 0, 0 },
		{ 0, 0, 0, 0x0400 }, { 0x4050, 0x0003, 0, 0 }, { 0, 0, 0, 0x0400 },
		{ 0x4050, 0, 0, 0 }, { 0, 0, 0, 0x0400 }, { 0, 0, 0, 0 },
	};
	unsigned int nh = phase2 ? 12u : 10u, n = nh + 24u, e, k;

	for (e = 0; e < n; e++) {
		const uint16_t *src = e < nh ? (phase2 ? head2[e] : head1[e]) : tail[e - nh];

		for (k = 0; k < 4; k++)
			out[e][k] = src[k];
		if ((out[e][0] & 0xc000u) == 0x4000u && cs == 2u) {
			out[e][0] = (uint16_t)((out[e][0] & 0x3fffu) | 0x8000u);
			out[e][3] |= 0x0010u;
		}
	}
	return n;
}

/*
 * CSR[0x020027] burst repeat count (docsClean/07 BitTimeControl contract).
 */
static inline uint16_t acsm_repeat_20027(uint8_t msg_misc, uint8_t bit_time_ctrl,
					 int is_eye_mode)
{
	unsigned int b;

	if (msg_misc & 0x04u)
		return 0;
	b = bit_time_ctrl & 7u;
	if (b == 0 || !is_eye_mode)
		return 0x000fu;
	return (uint16_t)((1u << b) - 1u);
}

/* MMIO sequencer functions (implemented in src/train/acsm.c). */
void acsm_delay_dfi_clks(uint32_t dfi_clks, uint8_t shift);
void acsm_write_words(uint16_t *cur, const uint16_t *w, unsigned int n);
void acsm_emit_nop(uint16_t *cur, unsigned int r);
void acsm_emit_mrw(uint16_t *cur, unsigned int cs, unsigned int ma, unsigned int op);
int acsm_run_oneshot(uint8_t ps, uint16_t start_slot, uint16_t end_slot,
		     uint16_t rep_20027, uint8_t shift, uint32_t *polls_out);
int acsm_mrw_burst(uint8_t ps, uint8_t shift, unsigned int cs,
		   const uint8_t *ma, const uint8_t *op, unsigned int n,
		   uint32_t *polls_out);
unsigned int acsm_load_burst_p0(uint8_t ps, unsigned int cs);
unsigned int acsm_load_burst_1d_rdc(unsigned int cs);
unsigned int acsm_load_burst_1d_rdc_ps(uint8_t ps, unsigned int cs);
unsigned int acsm_load_slots(uint8_t ps, uint16_t start_slot, const uint16_t *w,
			     unsigned int nslots);
unsigned int acsm_load_gen(uint8_t ps, uint16_t start_slot, unsigned int nslots,
			   void (*gen)(unsigned int, unsigned int, uint16_t *),
			   unsigned int cs);
unsigned int acsm_load_rxen_burst(uint8_t ps, int phase2, unsigned int cs,
				  unsigned int *nslots);

#endif
