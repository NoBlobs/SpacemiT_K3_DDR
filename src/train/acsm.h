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
unsigned int acsm_load_rxen_burst(uint8_t ps, int phase2, unsigned int cs,
				  unsigned int *nslots);

#endif
