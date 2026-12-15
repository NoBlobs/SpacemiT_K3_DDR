// SPDX-License-Identifier: GPL-2.0-or-later
/* Copyright (C) 2026 Thalles Campagnani */
/*
 * ACSM SRAM writer and sequencer trigger (docsClean/07, appendix-acsm-encoding).
 */
#include <stdint.h>
#include "common/log.h"
#include "hal/mmio.h"
#include "hal/timer.h"
#include "train/acsm.h"

#define CSR_PACE	0x20024u
#define CSR_ACSM_RUN	0x20020u
#define CSR_ACSM_DONE	0x20021u
#define CSR_ACSM_START	0x20022u
#define CSR_ACSM_STOP	0x20023u
#define CSR_ACSM_MODE	0x20027u

void acsm_delay_dfi_clks(uint32_t dfi_clks, uint8_t shift)
{
	uint32_t ticks = delay_scaled(dfi_clks, shift);

	if (ticks < 16u)
		(void)csr_rd(CSR_PACE);
	else
		timer_delay_ticks(ticks);
}

void acsm_write_words(uint16_t *cur, const uint16_t *w, unsigned int n)
{
	uint32_t a = ACSM_SRAM_ARC + 2u * (*cur);
	unsigned int i;

	for (i = 0; i < n; i++)
		wr16(a + 2u * i, w[i]);
	*cur = (uint16_t)(*cur + n);
}

void acsm_emit_nop(uint16_t *cur, unsigned int r)
{
	uint16_t s[8];

	acsm_pack_nop(r, s);
	acsm_write_words(cur, s, 8);
}

void acsm_emit_mrw(uint16_t *cur, unsigned int cs, unsigned int ma, unsigned int op)
{
	uint16_t s[8];

	acsm_pack_mrw(cs, ma, op, s);
	acsm_write_words(cur, s, 8);
	acsm_emit_nop(cur, acsm_nop_count(17, 8));
}

int acsm_run_oneshot(uint8_t ps, uint16_t start_slot, uint16_t end_slot,
		     uint16_t rep_20027, uint8_t shift, uint32_t *polls_out)
{
	uint32_t n = 0;
	uint16_t done;

	csr_wr(CSR_ACSM_START + ps, start_slot);
	csr_wr(CSR_ACSM_MODE, rep_20027);
	acsm_delay_dfi_clks(6, shift);
	csr_wr(CSR_ACSM_STOP + ps, end_slot);
	csr_wr(CSR_ACSM_RUN, 1);
	done = csr_rd(CSR_ACSM_DONE);
	while (!done && n < ACSM_POLL_MAX) {
		done = csr_rd(CSR_ACSM_DONE);
		n++;
	}
	csr_wr(CSR_ACSM_RUN, 0);
	if (polls_out)
		*polls_out = n;
	return done ? 0 : -1;
}

static unsigned int acsm_write_verified(uint8_t ps, uint16_t start_slot,
					const uint16_t *w, unsigned int n_hw)
{
	uint16_t s37 = csr_rd(0x20037u);
	uint16_t s41 = csr_rd(0x20041u + ps), s2a = csr_rd(0x2002au);
	unsigned int i, t, bad = 0;

	csr_wr(0x20041u + ps, 0);
	csr_wr(0x2002au, 0);
	csr_wr(0x20037u, (uint16_t)(s37 | (1u << 6)));
	for (t = 0; t < 4; t++) {
		uint32_t a = ACSM_SRAM_ARC + 8u * start_slot;

		if (t)
			timer_delay_ticks(400000);
		bad = 0;
		for (i = 0; i < n_hw; i++) {
			uint16_t got;

			wr16(a + 2u * i, w[i]);
			got = rd16(a + 2u * i);
			if (got != w[i]) {
				if (!bad && t == 3)
					log_words(0, LOG_ID_ASSERT, 4, start_slot, i,
						  w[i], got);
				bad++;
			}
		}
		if (!bad)
			break;
	}
	csr_wr(0x20037u, (uint16_t)(s37 & ~(1u << 6)));
	csr_wr(0x2002au, s2a);
	csr_wr(0x20041u + ps, s41);
	return bad;
}

int acsm_mrw_burst(uint8_t ps, uint8_t shift, unsigned int cs,
		   const uint8_t *ma, const uint8_t *op, unsigned int n,
		   uint32_t *polls_out)
{
	uint16_t buf[80], cur = 0;
	unsigned int i;

	acsm_pack_nop(0, &buf[cur]);
	cur += 8u;
	for (i = 0; i < n && (cur + 16u) <= 80u; i++) {
		acsm_pack_mrw(cs, ma[i], op[i], &buf[cur]);
		cur += 8u;
		acsm_pack_nop(acsm_nop_count(17, 8), &buf[cur]);
		cur += 8u;
	}
	if (acsm_write_verified(ps, 0, buf, cur))
		return -1;
	return acsm_run_oneshot(ps, 0, (uint16_t)((cur >> 2) - 1u), 0, shift, polls_out);
}

unsigned int acsm_load_burst_p0(uint8_t ps, unsigned int cs)
{
	uint16_t buf[20][4];

	acsm_pack_burst_p0(cs, buf);
	return acsm_write_verified(ps, ACSM_BURST_ENTRY, &buf[0][0], 80);
}

unsigned int acsm_load_burst_1d_rdc(unsigned int cs)
{
	uint16_t buf[10][4];
	unsigned int e, k, bad = 0;

	acsm_pack_burst_1d_rdc(cs, buf);
	for (e = 0; e < 10; e++) {
		uint32_t a = ACSM_SRAM_ARC + 8u * (ACSM_BURST_ENTRY + e);

		for (k = 0; k < 4; k++) {
			wr16(a + 2u * k, buf[e][k]);
			bad += rd16(a + 2u * k) != buf[e][k];
		}
	}
	return bad;
}

/* the same burst through the verified ACSM SRAM write (gate 0x20037 bit 6) */
unsigned int acsm_load_burst_1d_rdc_ps(uint8_t ps, unsigned int cs)
{
	uint16_t buf[10][4];

	acsm_pack_burst_1d_rdc(cs, buf);
	return acsm_write_verified(ps, ACSM_BURST_ENTRY, &buf[0][0], 40);
}

/* RxEn mode 0 slot-0 burst (verified write; the contract writes it ungated) */
unsigned int acsm_load_rxen_burst(uint8_t ps, int phase2, unsigned int cs,
				  unsigned int *nslots)
{
	uint16_t buf[ACSM_RXEN_SLOTS_MAX][4];
	unsigned int n = acsm_pack_rxen_burst(phase2, cs, buf);

	*nslots = n;
	/* Experiment 090: docsClean/07 phase 1 uses direct slot-0 writes.
	 * Reload through the verified gate if any halfword differs. */
	if (!phase2) {
		unsigned int bad = 0, first = 0, pair = 0;

		for (unsigned int i = 0; i < 4u * n; i++)
			wr16(ACSM_SRAM_ARC + 2u * i, buf[i / 4][i % 4]);
		for (unsigned int i = 0; i < 4u * n; i++) {
			uint16_t got = rd16(ACSM_SRAM_ARC + 2u * i);
			uint16_t want = buf[i / 4][i % 4];

			if (got != want) {
				if (!bad) {
					first = i;
					pair = ((uint32_t)want << 16) | got;
				}
				bad++;
			}
		}
		log_words(0, LOG_ID_ASSERT, 6, 0x3e0u, cs, n, bad, first, pair);
		if (!bad)
			return 0;
	}
	return acsm_write_verified(ps, 0, &buf[0][0], 4u * n);
}

unsigned int acsm_load_slots(uint8_t ps, uint16_t start_slot, const uint16_t *w,
			     unsigned int nslots)
{
	return acsm_write_verified(ps, start_slot, w, 4u * nslots);
}

/* the gated, verified SRAM write, one generated slot at a time */
unsigned int acsm_load_gen(uint8_t ps, uint16_t start_slot, unsigned int nslots,
			   void (*gen)(unsigned int, unsigned int, uint16_t *),
			   unsigned int cs)
{
	uint16_t s37 = csr_rd(0x20037u);
	uint16_t s41 = csr_rd(0x20041u + ps), s2a = csr_rd(0x2002au);
	unsigned int e, k, t, bad = 0;

	csr_wr(0x20041u + ps, 0);
	csr_wr(0x2002au, 0);
	csr_wr(0x20037u, (uint16_t)(s37 | (1u << 6)));
	for (t = 0; t < 4; t++) {
		uint32_t a = ACSM_SRAM_ARC + 8u * start_slot;

		if (t)
			timer_delay_ticks(400000);
		bad = 0;
		for (e = 0; e < nslots; e++) {
			uint16_t o[4];

			gen(e, cs, o);
			for (k = 0; k < 4; k++, a += 2u) {
				wr16(a, o[k]);
				if (rd16(a) != o[k]) {
					if (!bad && t == 3)
						log_words(0, LOG_ID_ASSERT, 4, start_slot, e, k, o[k]);
					bad++;
				}
			}
		}
		if (!bad)
			break;
	}
	csr_wr(0x20037u, (uint16_t)(s37 & ~(1u << 6)));
	csr_wr(0x2002au, s2a);
	csr_wr(0x20041u + ps, s41);
	return bad;
}
