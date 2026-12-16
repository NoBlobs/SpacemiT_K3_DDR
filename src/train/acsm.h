/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Copyright (C) 2026 Thalles Campagnani */
/**
 * ACSM (address/command state machine) encoders and sequencer interface
 * (``docsClean/appendix-acsm-encoding``).
 *
 * The ``static inline`` encoders are pure (no MMIO) and unit-tested on the
 * host (``tests/test_acsm.c``). A slot is four SRAM halfwords ``S0..S3``:
 * ``S0`` holds the chip select in bits 15:14, the command and its payload;
 * ``S3`` bit 4 selects rank 1 in the training bursts; ``S3`` bits 15:8 hold
 * the timed-NOP count. Slot generators (``acsm_*_slot()``) build one slot at
 * a time for :c:func:`acsm_load_gen`.
 */
/**/
#ifndef TRAIN_ACSM_H
#define TRAIN_ACSM_H

#include <stdint.h>
#include "train/devinit_calc.h"

/** ARC address of the ACSM SRAM (host index ``0x41000``). */
#define ACSM_SRAM_ARC		0x90082000u
/** First slot of the data-eye training bursts. */
#define ACSM_BURST_ENTRY	200u
/** AN18 Pattern 0 length including both zero terminator slots. */
#define ACSM_P0_SLOTS		22u
/** Inclusive stop of the Pattern 0 eye sweep. */
#define ACSM_P0_STOP		(ACSM_BURST_ENTRY + ACSM_P0_SLOTS - 1u)
/** AN19 MxRdLat command calls expand to slots 0 through 19. */
#define ACSM_MRL_SLOTS		20u
/**
 * Most done polls of a one-shot before :c:func:`acsm_run_oneshot` gives up.
 */
#define ACSM_POLL_MAX		25000u

/**
 * Encode a broadcast ``SRX`` (self-refresh exit) with the end flag.
 *
 * Args:
 *     s: Receives the 8 halfwords.
 */
static inline void acsm_pack_srx(uint16_t s[8])
{
	s[0] = 0xc028u;
	s[1] = 0;
	s[2] = 0;
	s[3] = 0x0010u;
	s[4] = s[5] = s[6] = s[7] = 0;
}

/**
 * Encode an MRW pair (MRW-1 in ``S0``, MRW-2 in ``S4``).
 *
 * Args:
 *     cs: Chip-select mask.
 *     ma: Mode-register address.
 *     op: Mode-register value.
 *     s: Receives the 8 halfwords.
 */
static inline void acsm_pack_mrw(unsigned int cs, unsigned int ma,
				 unsigned int op, uint16_t s[8])
{
	s[0] = acsm_mrw1(cs, ma);
	s[1] = s[2] = s[3] = 0;
	s[4] = acsm_mrw2(cs, op);
	s[5] = s[6] = s[7] = 0;
}

/**
 * Encode a timed NOP pair.
 *
 * Args:
 *     r: Repeat count (0 = plain NOP).
 *     s: Receives the 8 halfwords.
 */
static inline void acsm_pack_nop(unsigned int r, uint16_t s[8])
{
	s[0] = s[1] = s[2] = 0;
	s[3] = acsm_nop_hw3(r);
	s[4] = s[5] = s[6] = 0;
	s[7] = acsm_nop_hw7(r);
}

/**
 * Pack a logical 8-halfword descriptor ``hw[0..7]`` into SRAM halfwords
 * (the single-command case of ``docsClean`` appendix §3).
 *
 * Args:
 *     hw: The descriptor.
 *     s: Receives the 8 halfwords.
 */
static inline void acsm_pack_pair(const uint16_t hw[8], uint16_t s[8])
{
	s[0] = (uint16_t)(((hw[5] & 3u) << 14) | (hw[3] & 0x007fu) |
			  ((hw[4] & 0x007fu) << 7));
	s[1] = (uint16_t)((hw[7] << 4) | (hw[6] & 0x0003u));
	s[2] = (uint16_t)(hw[7] & 0x1fffu);
	s[3] = (uint16_t)((hw[0] & 1u) << 4);
	s[4] = s[5] = s[6] = s[7] = 0;
}

/**
 * Encode the 48-halfword variant-1 ZQ calibration burst of DevInit step 6.2:
 * 5-cycle NOP, MPC ``0x86`` (commands ``0x25``/``0x26``), NOPs of 16, 16, 1
 * and 10 cycles.
 *
 * Args:
 *     s: Receives the 48 halfwords.
 */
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

/**
 * Encode the ``Pattern = 0`` write-then-read burst (22 slots, entries
 * 200-221): ``CAS(WS_WR)`` + ``WFF``, then ``CAS(WS_RD)`` + ``RFF``.
 *
 * Replace both rank fields on selected slots of the rank-1 capture.
 *
 * Args:
 *     cs: 1 = rank 0, 2 = rank 1, 3 = both.
 *     out: Receives the 22 slots including zero padding at 220 and 221.
 */
static inline void acsm_pack_burst_p0(unsigned int cs, uint16_t out[ACSM_P0_SLOTS][4])
{
	static const uint16_t base[ACSM_P0_SLOTS][4] = {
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

	for (e = 0; e < ACSM_P0_SLOTS; e++) {
		for (k = 0; k < 4; k++) {
			uint16_t v = base[e][k];

			if (k == 0 && (v & 0xc000u))
				v = (uint16_t)((v & 0x3fffu) | ((cs & 3u) << 14));
			if (k == 3 && (base[e][0] & 0xc000u))
				v = (uint16_t)((v & ~0x10u) | acsm_cs_hw3(cs));
			out[e][k] = v;
		}
	}
}

/**
 * Encode the older 10-slot 1D ``RDC`` read-calibration burst (entries
 * 200-209) for ``Pattern`` 4 or 7. Same rank-1 table as
 * :c:func:`acsm_pack_burst_p0`; superseded by :c:func:`acsm_rdc_slot`.
 *
 * Args:
 *     cs: Chip-select mask.
 *     out: Receives the 10 slots.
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
			if (k == 3 && (base[e][0] & 0xc000u))
				v = (uint16_t)((v & ~0x10u) | acsm_cs_hw3(cs));
			out[e][k] = v;
		}
	}
}

/** Slots of the WrLvl sync burst. */
#define ACSM_WRLVL_SYNC_SLOTS	12u

/**
 * Encode the WrLvl 3-command ``DES``/``NOP`` sync burst (``docsClean/07``
 * ``2574eaf``), 12 slots at ``DfiFreqRatio = 4``: slots 0, 6 and 8 set, all
 * others 0.
 *
 * Args:
 *     cs: 1 = rank 0, 2 = rank 1 (``S3 | 0x0010``).
 *     out: Receives the 12 slots.
 */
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

/**
 * One slot of the RxEn opening or closing MRW burst (answer AN9, ratio 4):
 * ``MR10``, ``MR18`` and ``MR46`` (zero on K3), each MRW pair followed by a
 * NOP pair (repeat count 16).
 *
 * Args:
 *     e: Slot, ``0..11`` (four per MRW: MRW-1, MRW-2, NOP, NOP).
 *     cs: Chip-select mask.
 *     mr10: ``MR10`` value.
 *     mr18: ``MR18`` value.
 *     o: Receives the slot.
 */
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

/**
 * One slot of the RDC pattern setup: MRWs of ``MR20``, ``MR33``, ``MR34``,
 * ``MR31``, ``MR32`` (pattern ``0x36``/``0xa5``, invert ``0xaa``), each
 * followed by a NOP pair of repeat count 15 (answer AN4: at ratio 4 each
 * RDC setup MRW needs 32 more DFI clocks). The channel enables are
 * independent of the two-bit descriptor chip select.
 *
 * Args:
 *     e: Slot, ``0..19``.
 *     cs: Chip-select mask.
 *     o: Receives the slot.
 */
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

/**
 * As :c:func:`acsm_rdc_mrw_slot`, with every pattern and invert MR written
 * as 0 (answer AN2 reception control: ``MR20`` and the spacing kept,
 * inversion off): an all-zero RDC pattern.
 *
 * Args:
 *     e: Slot, ``0..19``.
 *     cs: Chip-select mask.
 *     o: Receives the slot.
 */
static inline void acsm_rdc_zero_slot(unsigned int e, unsigned int cs, uint16_t o[4])
{
	acsm_rdc_mrw_slot(e, cs, o);
	if (e >= 4 && e % 4 == 1)
		o[0] = acsm_mrw2(cs, 0);
}

/**
 * As :c:func:`acsm_rdc_zero_slot`, with ``MR33`` and ``MR34`` = ``0xff``:
 * an all-ones RDC pattern.
 *
 * Args:
 *     e: Slot, ``0..19``.
 *     cs: Chip-select mask.
 *     o: Receives the slot.
 */
static inline void acsm_rdc_ones_slot(unsigned int e, unsigned int cs, uint16_t o[4])
{
	acsm_rdc_zero_slot(e, cs, o);
	if (e == 5 || e == 9)
		o[0] = acsm_mrw2(cs, 0xff);
}

/**
 * One slot of the 18-slot 1D ``RDC`` burst at entries 200-217
 * (``docsClean`` ``5abb35f``); slot 10 is the ``RDC``.
 *
 * Args:
 *     e: Slot, ``0..17``.
 *     cs: 1 = rank 0, 2 = rank 1 (``S0`` to ``0x80xx``, ``S3 | 0x0010``).
 *     o: Receives the slot.
 */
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

/** Slots of the WrLvl Part A burst (``docsClean`` ``5abb35f``, 6400 MT/s). */
#define ACSM_WRLVL_A_SLOTS	26u
/** Slots of the WrLvl Part B burst, generated one slot at a time to save DMEM. */
#define ACSM_WRLVL_B_SLOTS	376u

/**
 * Encode a WrLvl ``MR18`` MRW pair. Its ``S3``/``S7`` carry the rank flag,
 * and the closing MRW also a phase marker (``0x400``) independent of the OP.
 *
 * Args:
 *     cs: Chip-select mask.
 *     op: ``MR18`` value.
 *     closing: Non-zero for the closing MRW.
 *     s: Receives the 8 halfwords.
 */
static inline void acsm_wrlvl_mr18(unsigned int cs, uint8_t op, int closing, uint16_t s[8])
{
	acsm_pack_mrw(cs, 18, op, s);
	s[7] = cs == 2 ? 0x10u : 0;
	s[3] = s[7] | (closing ? 0x400u : 0);
}

/**
 * Convert the Part A tracker ``0x01<d>0aa`` (coarse ``[15:10]``, fine
 * ``[9:0]``) to the delay layout of ``0x01<d>02a`` (coarse ``[11:6]``), before
 * the first lane-0 write (answer AN12).
 *
 * Args:
 *     aa: Tracker value.
 *
 * Returns:
 *     The delay.
 */
static inline uint16_t wrlvl_delay(uint16_t aa)
{
	return ((aa & 0xfc00u) >> 4) | (aa & 0x03ffu);
}

/**
 * Part B start value: the converted Part A result plus ``0x20``.
 *
 * Args:
 *     aa: Part A tracker value.
 *
 * Returns:
 *     The seed of ``0x01<d>02a + rank``.
 */
static inline uint16_t wrlvl_b_seed(uint16_t aa)
{
	return wrlvl_delay(aa) + 0x20u;
}

/**
 * Encode the two command slots that precede ``MR3`` in LPCA (answer AN16),
 * without their NOP pairs.
 *
 * Args:
 *     cs: Chip-select mask.
 *     s: Receives the 8 halfwords.
 */
static inline void acsm_mr3_preamble(unsigned int cs, uint16_t s[8])
{
	for (unsigned int i = 0; i < 8; i++)
		s[i] = 0;
	s[0] = (cs << 14) | 0x1c38u;
	s[4] = (cs << 14) | 0x2040u;
	s[3] = s[7] = acsm_cs_hw3(cs);
}

/**
 * Encode a four-slot low-speed MRW (answer AN12), without its NOPs.
 *
 * Args:
 *     cs: Chip-select mask.
 *     ma: Mode-register address.
 *     op: Mode-register value.
 *     s: Receives the 16 halfwords.
 */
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

/**
 * Encode the LPCA ``MR12`` (CA VREF) write: NOP, low-speed MRW, NOP.
 *
 * Args:
 *     cs: Chip-select mask.
 *     op: ``MR12`` value.
 *     s: Receives the 32 halfwords.
 */
static inline void lpca_mr12(unsigned int cs, uint8_t op, uint16_t s[32])
{
	acsm_pack_nop(4, s);
	acsm_slow_mrw(cs, 12, op, s + 8);
	acsm_pack_nop(5, s + 24);
}

/**
 * One slot of the WrLvl Part A burst. Slot 10 is the ``RD``/WCK strobe,
 * without chip select (the rank was armed by ``MR18``).
 *
 * Args:
 *     e: Slot, ``0 .. ACSM_WRLVL_A_SLOTS - 1``.
 *     cs: 1 = rank 0, 2 = rank 1 (``S3 | 0x0010`` on the rank slots).
 *     o: Receives the slot.
 */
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

/**
 * One slot of the WrLvl Part B burst: the slow ``MR18`` writes, the WCK
 * high/low toggles, the two strobe-capture reads (slots 236 and 240) and the
 * closing ``MR18`` writes. Slot ``S3`` defaults to ``0x0400`` on even and 0 on
 * odd slots.
 *
 * Args:
 *     e: Slot, ``0 .. ACSM_WRLVL_B_SLOTS - 1``.
 *     cs: 1 = rank 0, 2 = rank 1.
 *     o: Receives the slot.
 */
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

/** Slots of the larger (phase 2) RxEn burst. */
#define ACSM_RXEN_SLOTS_MAX	36u

/**
 * Encode an RxEn mode-0 slot-0 burst (``docsClean/07`` ``e56f1e7``).
 *
 * Phase 1 has 34 slots (``0..33``); phase 2 has 36 (``0..35``, ``RDC`` #3 and
 * #4 one slot later).
 *
 * Args:
 *     phase2: Non-zero for the phase-2 burst.
 *     cs: 1 = rank 0 (``S0 0x40xx``); 2 = rank 1 (``S0 0x80xx``,
 *         ``S3 | 0x0010`` on the chip-select slots).
 *     out: Receives the slots.
 *
 * Returns:
 *     The number of slots.
 */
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

/**
 * Burst repeat count of ``0x020027`` (``docsClean/07`` ``BitTimeControl``
 * contract).
 *
 * Args:
 *     msg_misc: ``MsgMisc``; bit 2 forces a single burst.
 *     bit_time_ctrl: ``BitTimeControl``.
 *     is_eye_mode: Non-zero for data-eye sweeps.
 *
 * Returns:
 *     ``0`` (one burst), ``0x000f`` (16 bursts) or
 *     ``(1 << (BitTimeControl & 7)) - 1`` in eye mode.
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
/** Saved channel routing for a temporarily isolated MRW sequence. */
struct acsm_route {
	/** Rank masks of channels A and B (0x020072 and 0x020073). */
	uint16_t a, b;
	/** Channel disable mask (0x02007a). */
	uint16_t mask;
	/** Enable control (0x02007e). */
	uint16_t enable;
};

uint16_t acsm_fail_mask(uint32_t pb, unsigned int d, unsigned int nl);
void acsm_select_channel(struct acsm_route *saved, unsigned int ch, uint8_t cs, uint8_t shift);
void acsm_restore_channels(const struct acsm_route *saved, uint8_t shift);
int acsm_unit_mrw(uint8_t ps, uint8_t shift, unsigned int unit,
		  const uint8_t *ma, const uint8_t *op, unsigned int n, uint32_t *polls);

int acsm_mrw_burst(uint8_t ps, uint8_t shift, unsigned int cs,
		   const uint8_t *ma, const uint8_t *op, unsigned int n,
		   uint32_t *polls_out);
unsigned int acsm_load_mrl(uint8_t ps, unsigned int cs);
unsigned int acsm_load_burst_p0(uint8_t ps, unsigned int cs);
unsigned int acsm_load_burst_1d_rdc_ps(uint8_t ps, unsigned int cs);
unsigned int acsm_load_slots(uint8_t ps, uint16_t start_slot, const uint16_t *w,
			     unsigned int nslots);
unsigned int acsm_load_gen(uint8_t ps, uint16_t start_slot, unsigned int nslots,
			   void (*gen)(unsigned int, unsigned int, uint16_t *),
			   unsigned int cs);
unsigned int acsm_load_rxen_burst(uint8_t ps, int phase2, unsigned int cs,
				  unsigned int *nslots);

#endif
