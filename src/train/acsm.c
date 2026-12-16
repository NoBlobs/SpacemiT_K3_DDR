// SPDX-License-Identifier: GPL-2.0-or-later
/* Copyright (C) 2026 Thalles Campagnani */
/**
 * ACSM SRAM writers and sequencer trigger (``docsClean/07``,
 * ``appendix-acsm-encoding``).
 *
 * PMU writes to the ACSM SRAM (``0x41000``, ARC ``0x90082000``) only land
 * with the gate of experiment 020: ``0x20041 = 0``, ``0x2002a = 0`` and
 * ``0x20037[6] = 1`` while writing, then the previous values back before the
 * sequencer runs. :c:func:`acsm_write_verified` and :c:func:`acsm_load_gen`
 * do that and read every halfword back.
 */
/**/
#include <stdint.h>
#include "common/log.h"
#include "hal/mmio.h"
#include "hal/timer.h"
#include "train/acsm.h"

/** CSR read as a short pacing delay. */
#define CSR_PACE	0x20024u
/** Sequencer run (1 = start, 0 = stop). */
#define CSR_ACSM_RUN	0x20020u
/** Sequencer done (active high). */
#define CSR_ACSM_DONE	0x20021u
/** First slot of the one-shot (``+ pstate``). */
#define CSR_ACSM_START	0x20022u
/** Last slot of the one-shot (``+ pstate``). */
#define CSR_ACSM_STOP	0x20023u
/** Burst repeat count: ``N - 1`` extra repetitions. */
#define CSR_ACSM_MODE	0x20027u

/**
 * Wait a number of DFI clocks (``delay_dfi_clks()`` of ``docsClean/07``).
 *
 * Below 16 RTC ticks the wait is a single CSR read.
 *
 * Args:
 *     dfi_clks: DFI clocks.
 *     shift: From :c:func:`delay_shift`.
 */
void acsm_delay_dfi_clks(uint32_t dfi_clks, uint8_t shift)
{
	uint32_t ticks = delay_scaled(dfi_clks, shift);

	if (ticks < 16u)
		(void)csr_rd(CSR_PACE);
	else
		timer_delay_ticks(ticks);
}

/**
 * Write halfwords to the ACSM SRAM at a cursor, without the gate (DevInit
 * path).
 *
 * Args:
 *     cur: Cursor in halfwords; advanced by ``n``.
 *     w: Halfwords.
 *     n: Number of halfwords.
 */
void acsm_write_words(uint16_t *cur, const uint16_t *w, unsigned int n)
{
	uint32_t a = ACSM_SRAM_ARC + 2u * (*cur);
	unsigned int i;

	for (i = 0; i < n; i++)
		wr16(a + 2u * i, w[i]);
	*cur = (uint16_t)(*cur + n);
}

/**
 * Write one timed NOP pair at the cursor.
 *
 * Args:
 *     cur: Cursor in halfwords; advanced by 8.
 *     r: Repeat count.
 */
void acsm_emit_nop(uint16_t *cur, unsigned int r)
{
	uint16_t s[8];

	acsm_pack_nop(r, s);
	acsm_write_words(cur, s, 8);
}

/**
 * Write one MRW pair and the inter-MRW NOP (17 cycles, divisor 8) at the
 * cursor.
 *
 * Args:
 *     cur: Cursor in halfwords; advanced by 16.
 *     cs: Chip-select mask.
 *     ma: Mode-register address.
 *     op: Mode-register value.
 */
void acsm_emit_mrw(uint16_t *cur, unsigned int cs, unsigned int ma, unsigned int op)
{
	uint16_t s[8];

	acsm_pack_mrw(cs, ma, op, s);
	acsm_write_words(cur, s, 8);
	acsm_emit_nop(cur, acsm_nop_count(17, 8));
}

/**
 * Run the sequencer once over a range of slots and wait for it.
 *
 * Args:
 *     ps: Pstate offset of ``0x020022``/``0x020023``.
 *     start_slot: First slot.
 *     end_slot: Last slot (inclusive).
 *     rep_20027: Value of ``0x020027`` (``N - 1`` extra bursts).
 *     shift: From :c:func:`delay_shift`.
 *     polls_out: If not NULL, receives the number of done polls.
 *
 * Returns:
 *     0 when done, -1 after ``ACSM_POLL_MAX`` polls.
 */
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

/**
 * Gated ACSM SRAM write, read back halfword by halfword, retried up to four
 * times 1 ms apart.
 *
 * Args:
 *     ps: Pstate offset of ``0x020041``.
 *     start_slot: First slot (4 halfwords per slot).
 *     w: Halfwords.
 *     n_hw: Number of halfwords.
 *
 * Returns:
 *     Number of halfwords that still differ after the last try (0 = success).
 */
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

/**
 * Send a list of MRWs to the DRAM: a NOP, then each MRW with its inter-MRW
 * NOP, written to slot 0 and run once.
 *
 * Reject empty or oversized lists before touching the sequencer.
 *
 * Args:
 *     ps: Pstate offset.
 *     shift: From :c:func:`delay_shift`.
 *     cs: Chip-select mask.
 *     ma: Mode-register addresses.
 *     op: Mode-register values.
 *     n: Number of MRWs.
 *     polls_out: If not NULL, receives the number of done polls.
 *
 * Returns:
 *     0 on success, -1 for an invalid count, SRAM mismatch or timeout.
 */
int acsm_mrw_burst(uint8_t ps, uint8_t shift, unsigned int cs,
		   const uint8_t *ma, const uint8_t *op, unsigned int n,
		   uint32_t *polls_out)
{
	uint16_t buf[80], cur = 0;
	unsigned int i;

	if (!n || n > (sizeof(buf) / sizeof(buf[0]) - 8u) / 16u)
		return -1;
	acsm_pack_nop(0, &buf[cur]);
	cur += 8u;
	for (i = 0; i < n; i++) {
		acsm_pack_mrw(cs, ma[i], op[i], &buf[cur]);
		cur += 8u;
		acsm_pack_nop(acsm_nop_count(17, 8), &buf[cur]);
		cur += 8u;
	}
	if (acsm_write_verified(ps, 0, buf, cur))
		return -1;
	return acsm_run_oneshot(ps, 0, (uint16_t)((cur >> 2) - 1u), 0, shift, polls_out);
}

/**
 * Load the 22-slot ``Pattern = 0`` write-then-read burst at entry 200.
 *
 * Args:
 *     ps: Pstate offset.
 *     cs: Chip-select mask.
 *
 * Returns:
 *     Halfwords that differ (0 = success).
 */
unsigned int acsm_load_burst_p0(uint8_t ps, unsigned int cs)
{
	uint16_t buf[ACSM_P0_SLOTS][4];

	acsm_pack_burst_p0(cs, buf);
	return acsm_write_verified(ps, ACSM_BURST_ENTRY, &buf[0][0], 4u * ACSM_P0_SLOTS);
}

/**
 * Load the AN19 MxRdLat burst at slot zero. Skip the four Pattern 0
 * lead slots, deselect the idle DES slots and append a zero DES pair.
 *
 * Args:
 *     ps: Pstate offset.
 *     cs: Rank selection (1 for rank 0, 2 for rank 1).
 *
 * Returns:
 *     Number of halfwords that failed verification, zero on success.
 */
unsigned int acsm_load_mrl(uint8_t ps, unsigned int cs)
{
	uint16_t buf[4 + ACSM_MRL_SLOTS][4] = { 0 };

	acsm_pack_burst_p0(cs, buf);
	for (unsigned int i = 4; i <= 16; i += 4) {
		buf[i][0] = 0;
		buf[i][3] &= ~0x10u;
	}
	return acsm_write_verified(ps, 0, &buf[4][0], 4u * ACSM_MRL_SLOTS);
}

/**
 * Load the 10-slot 1D diagnostic and clear slot 210 (appendix diagnostic).
 * Keep the execution stop at 209. The 18-slot RDC loader is independent.
 *
 * Args:
 *     ps: Pstate offset.
 *     cs: Chip-select mask.
 *
 * Returns:
 *     Halfwords that differ (0 = success).
 */
unsigned int acsm_load_burst_1d_rdc_ps(uint8_t ps, unsigned int cs)
{
	uint16_t buf[11][4] = { 0 };

	acsm_pack_burst_1d_rdc(cs, buf);
	return acsm_write_verified(ps, ACSM_BURST_ENTRY, &buf[0][0], 44);
}

/**
 * Load an RxEn mode-0 slot-0 burst.
 *
 * Both phases are written directly, as the contract does (experiment 091),
 * and read back; if any halfword differs, the mismatch is logged (tag
 * ``0x3e0``) and the burst is written again through the gate.
 *
 * Args:
 *     ps: Pstate offset.
 *     phase2: Non-zero for the phase-2 burst.
 *     cs: Chip-select mask (1 or 2).
 *     nslots: Receives the number of slots.
 *
 * Returns:
 *     Halfwords that differ (0 = success).
 */
unsigned int acsm_load_rxen_burst(uint8_t ps, int phase2, unsigned int cs,
				  unsigned int *nslots)
{
	uint16_t buf[ACSM_RXEN_SLOTS_MAX][4];
	unsigned int n = acsm_pack_rxen_burst(phase2, cs, buf);

	*nslots = n;
	/* Experiment 091: both RxEn phases use direct slot-0 writes.
	 * Reload through the verified gate if any halfword differs. */
	{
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
		if (!bad)
			return 0;
		log_words(0, LOG_ID_ASSERT, 6, 0x3e0u, cs, n, bad, first, pair);
	}
	return acsm_write_verified(ps, 0, &buf[0][0], 4u * n);
}

/**
 * Load whole slots through the gated, verified write.
 *
 * Args:
 *     ps: Pstate offset.
 *     start_slot: First slot.
 *     w: Halfwords, 4 per slot.
 *     nslots: Number of slots.
 *
 * Returns:
 *     Halfwords that differ (0 = success).
 */
unsigned int acsm_load_slots(uint8_t ps, uint16_t start_slot, const uint16_t *w,
			     unsigned int nslots)
{
	return acsm_write_verified(ps, start_slot, w, 4u * nslots);
}

/**
 * Gated, verified SRAM write of a burst generated one slot at a time (for
 * bursts too large for a DMEM buffer, such as the 378-slot WrLvl Part B).
 *
 * Args:
 *     ps: Pstate offset.
 *     start_slot: First slot.
 *     nslots: Number of slots.
 *     gen: Generator: ``gen(slot, cs, out[4])``.
 *     cs: Chip-select mask passed to the generator.
 *
 * Returns:
 *     Halfwords that differ after the last try (0 = success).
 */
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

/**
 * Write the channel controls and pulse ``0x02f0a0`` for 32 DFI clocks.
 *
 * Args:
 *     route: Chip selects and channel masks to commit.
 *     shift: From :c:func:`delay_shift`.
 */
static void acsm_route_apply(const struct acsm_route *route, uint8_t shift)
{
	csr_wr(0x20072u, route->a);
	csr_wr(0x20073u, route->b);
	csr_wr(0x2007eu, route->enable);
	csr_wr(0x2007au, route->mask);
	csr_wr(0x2f0a0u, 1);
	acsm_delay_dfi_clks(32, shift);
	csr_wr(0x2f0a0u, 0);
}

/**
 * Save both channel routes and isolate one channel for MRWs (AN9).
 *
 * Args:
 *     saved: Receives the four controls for the matching restore.
 *     ch: Channel index (0 for A, 1 for B).
 *     cs: Rank mask on the selected channel.
 *     shift: From :c:func:`delay_shift`.
 */
void acsm_select_channel(struct acsm_route *saved, unsigned int ch, uint8_t cs, uint8_t shift)
{
	struct acsm_route route = { ch ? 0 : cs, ch ? cs : 0, ch ? 0x0f : 0xf0, 0 };

	saved->a = csr_rd(0x20072u);
	saved->b = csr_rd(0x20073u);
	saved->enable = csr_rd(0x2007eu);
	saved->mask = csr_rd(0x2007au);
	acsm_route_apply(&route, shift);
}

/**
 * Restore both channels after an isolated burst, including on timeout.
 *
 * Args:
 *     saved: Controls captured before channel selection.
 *     shift: From :c:func:`delay_shift`.
 */
void acsm_restore_channels(const struct acsm_route *saved, uint8_t shift)
{
	acsm_route_apply(saved, shift);
}

/**
 * Send a list of MRWs to one populated channel and rank.
 * Restore the original routing before returning to the caller.
 *
 * Args:
 *     ps: Pstate offset.
 *     shift: From :c:func:`delay_shift`.
 *     unit: Message-block index ``2 * channel + rank`` (A0, A1, B0, B1).
 *     ma: Array of mode-register addresses.
 *     op: Array of values in the same order.
 *     n: Number of MRWs, from 1 to 4.
 *     polls: Optional output for the done-poll count if a burst runs.
 *
 * Returns:
 *     0 on success, -1 for an invalid list, SRAM mismatch or timeout.
 */
int acsm_unit_mrw(uint8_t ps, uint8_t shift, unsigned int unit,
		  const uint8_t *ma, const uint8_t *op, unsigned int n, uint32_t *polls)
{
	struct acsm_route saved;
	uint8_t cs = 1u << (unit & 1u);
	int rc;

	acsm_select_channel(&saved, unit >> 1, cs, shift);
	rc = acsm_mrw_burst(ps, shift, cs, ma, op, n, polls);
	acsm_restore_channels(&saved, shift);
	return rc;
}

/**
 * Lanes with mismatches or no samples on the last burst
 * (``b7 != 0 or b8 == 0``).
 *
 * Args:
 *     pb: Pstate bank offset.
 *     d: Dbyte.
 *     nl: Number of lanes.
 *
 * Returns:
 *     Bit ``l`` set when lane ``l`` failed.
 */
uint16_t acsm_fail_mask(uint32_t pb, unsigned int d, unsigned int nl)
{
	uint16_t m = 0;
	unsigned int l;

	for (l = 0; l < nl; l++)
		if (csr_rd(pb | 0x100b7u | (d << 12) | (l << 8)) ||
		    !csr_rd(pb | 0x100b8u | (d << 12) | (l << 8)))
			m |= (uint16_t)(1u << l);
	return m;
}
