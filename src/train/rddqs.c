// SPDX-License-Identifier: GPL-2.0-or-later
/* Copyright (C) 2026 Thalles Campagnani */
/**
 * RdDQS (``SequenceCtrl[3]``): 1D (``Pattern`` 4/7, ``RDC``) and 2D
 * (``Pattern 0``) read DQS delay and receiver VREF eye training
 * (``docsClean/07``, ``appendix-wrlvl-rdc``).
 *
 * The normal 1D pass requires a bounded window on both edges. Optional
 * comparator and gate diagnostics stop before 2D. The 2D pass sweeps the
 * outer VrefDAC (``0x01<d><l>4e``/``4f``) and the inner delay
 * (``0x01<d><l>10..13``) and picks the operating point on the eye contour.
 */
/**/
#include <stdint.h>
#include "common/log.h"
#include "common/msgblk.h"
#include "hal/mmio.h"
#include "hal/timer.h"
#include "train/acsm.h"
#include "train/devinit_calc.h"
#include "train/eye.h"
#include "train/train.h"

/** Lanes per dbyte, DBI lane 8 included. */
#define NLANES	9u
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

/** 2D contours of the dbyte being swept, one per lane (in ``.bss``, ~2.3 KiB, off the stack). */
static struct eye_contour rddqs_eye[NLANES];

/**
 * ``b5`` value that selects the compared beats: rising (pass 0) or falling
 * (pass 1), with bit 0 arming ``b7`` (answer AN2; the packed delay bit 7 is
 * always clear at 6400 MT/s).
 *
 * Args:
 *     pass: 0 rising, 1 falling.
 *
 * Returns:
 *     The ``b5`` value.
 */
static uint16_t edge_mask(unsigned int pass)
{
	return pass ? 0x1401u : 0x2801u;
}

/** Wait 300 ns after a VrefDAC write (``appendix-wrlvl-rdc``). */
static void settle_vref(void)
{
	timer_delay_ticks(3u * RTC_TICKS_PER_US / 10u);
}

/**
 * First linear delay of the RDC window of each active dbyte (:c:func:`rddqs_measure_bases`).
 */
static int delay_base[4];

/* Lanes 0..7 use the main sweep; lane 8 (DBI) needs the MR46 = 0x04 pass */
/**
 * Lanes of the main sweep; lane 8 (DBI) needs the ``MR46 = 0x04`` pass, not run here.
 */
#define NMAIN	8u
/** Select 0 for training, 1 for the constant-pattern probe, 2 for the gate probe, 3 for AN23 MRR. */
#ifndef RDC_DIAGNOSTIC
#define RDC_DIAGNOSTIC 0
#endif

/**
 * The 5-write sticky clear of ``0x01f0bb``.
 *
 * Args:
 *     pb: Pstate bank offset.
 */
static void sticky_clear_init(uint32_t pb)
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
static void sticky_clear(uint32_t pb)
{
	csr_wr(DB_CSR(pb, 0xf, 0, 0xbb), 0x03ffu);
	csr_wr(DB_CSR(pb, 0xf, 0, 0xbb), 0);
}

/**
 * Channel-commit pulse: ``0x02f0a0 = 1``, wait 32 DFI clocks, ``0``.
 *
 * Args:
 *     shift: From :c:func:`delay_shift`.
 */
static void pulse_2f0a0(uint8_t shift)
{
	uint32_t ticks = delay_scaled(0x20u, shift);

	csr_wr(0x2f0a0u, 1);
	if (ticks < 16u)
		(void)csr_rd(0x20024u);
	else
		timer_delay_ticks(ticks);
	csr_wr(0x2f0a0u, 0);
}

/** Experiment 058: pattern-generator samples, streamed later (no logging between the writes). */
static uint16_t pg_samples[4][4];

/**
 * Record the pattern-generator words ``0x070061..64`` (experiment 058).
 *
 * Args:
 *     phase: Sample slot, ``0..3``.
 */
static void sample_pg(unsigned int phase)
{
	for (unsigned int i = 0; i < 4; i++)
		pg_samples[phase][i] = csr_rd(0x70061u + i);
}

/**
 * Set the live preconditions before the first RdDQS burst (``docsClean/07``
 * ``d9daa53``, "Critical hardware preconditions", and the ``6c727d2``
 * handoff from WrLvl/RxEn): PLL mode, the per-lane ``0x01<d><l>80`` clear,
 * routing (``0x30084 = 1``, ``0x01000a = 1``, ``0x2006e = 1``,
 * ``0x20041 = 0``), both channels, the comparator block, the pattern
 * generator of the pattern used, and the comparator arming with the
 * 5-write sticky clear. ``0x20011 = 0x000f`` and ``0x01<d>00f = 0x1006``
 * come from DevInit (``34dc559``).
 *
 * Args:
 *     pb: Pstate bank offset.
 *     ps: Pstate offset.
 *     ratio: ``DfiFreqRatio``.
 *     cs_a: ``CsPresentChA``.
 *     cs_b: ``CsPresentChB``.
 *     rdc: Non-zero for ``Pattern`` 4 (RDC, 1D), zero for ``Pattern 0`` (2D).
 */
void rddqs_arm(uint32_t pb, uint8_t ps, uint8_t ratio,
		      uint8_t cs_a, uint8_t cs_b, int rdc)
{
	unsigned int d, l, off;

	csr_wr(0x200f8u, 0);
	csr_wr(0x200a2u, (uint16_t)((csr_rd(0x200a2u) & 0xfffcu) | 0x0002u));
	csr_wr(0x20090u, 1);
	/*
	 * Per-lane 0x01<d><l>80 (l = 0..7) cleared (docsClean/07 data-eye burst
	 * preconditions). Not the swizzle 0x01<d>080..087 of c2f4224: only
	 * l = 0 overlaps it, and its identity value is 0 anyway.
	 */
	for (d = 0; d < 4; d++) {
		for (l = 0; l < 8; l++)
			csr_wr(DB_CSR(pb, d, l, 0x80), 0);
		csr_wr(DB_CSR(pb, d, 0, 0xbe), 1);
		for (l = 1; l < NLANES; l++)
			csr_wr(DB_CSR(pb, d, l, 0xbe), 0);
	}
	csr_wr(0x20028u, 1);
	csr_wr(0x2f0a5u, 1);
	csr_wr(0x2f077u, 0);

	/* WrLvl/RxEn -> RdDQS handoff (docsClean 6c727d2) */
	csr_wr(0x7f060u, ratio == 4 ? 0x008cu : 0x000cu);
	csr_wr(0x7f065u, 0);
	/* capture & routing enables */
	/* AN15: inherit capture and compare enables from RxEn. */
	csr_wr(0x2006eu, 1);
	csr_wr(0x2002au, 1);
	csr_wr(0x20041u + ps, 0);
	csr_wr(DB_CSR(pb, 0xf, 0, 0x0a), 1);
	csr_wr(0x3f084u, 1);

	csr_wr(0x20072u, cs_a);
	csr_wr(0x20073u, cs_b);
	csr_wr(0x2007au, 0);
	csr_wr(0x2007eu, 0);
	csr_wr(0x200a3u, 1);
	csr_wr(0x200a3u, 0);
	csr_wr(0x20079u, 1);
	csr_wr(0x20079u, 0);
	csr_wr(0x20079u, 0x0040u);
	csr_wr(DB_CSR(pb, 0xf, 0, 0x56), 1);
	csr_wr(DB_CSR(pb, 0xf, 0, 0xa7), 0);
	csr_wr(DB_CSR(pb, 0xf, 0, 0xb0), ratio == 4 ? 0x34u : 0x30u);
	csr_wr(DB_CSR(pb, 0xf, 0, 0xb1), 1);
	csr_wr(DB_CSR(pb, 0xf, 0, 0xb2), 0);
	csr_wr(DB_CSR(pb, 0xf, 0, 0xb3), 1);
	csr_wr(DB_CSR(pb, 0xf, 0, 0xb4), 1);
	csr_wr(0x200c0u, 0);
	csr_wr(0x200c1u, 0);
	csr_wr(0x20042u, 0);
	csr_wr(0x20044u, 0);

	/* pattern generator */
	for (l = 0; l < NLANES; l++)
		for (off = 0x24; off <= 0x2b; off++)
			csr_wr(0x70000u | (l << 8) | off, rdc ? ((l & 1) ? 0x5ac9u : 0xa536u) : 0x5a3cu);
	csr_wr(0x7f0d6u, rdc ? 0 : 0x0100u);
	csr_wr(0x7f0d7u, rdc ? 0 : 0x0100u);
	if (rdc) {
		/* Pattern != 0 (RDC, 1D) */
		csr_wr(0x7f011u, 0x0010u);
		sample_pg(0);
		csr_wr(0x7f061u, 0xffffu);
		csr_wr(0x7f063u, 0xffffu);
		csr_wr(0x7f062u, 0xffffu);
		csr_wr(0x7f064u, 0xffffu);
		sample_pg(1);
		csr_wr(0x7f065u, 0x01ffu);
		/* AN3: enable Pattern 4 after the expected words and masks. */
		csr_wr(0x7f060u, 0x0085u);
	} else {
		/* Pattern = 0 (WFF -> RFF, 2D pass 1) */
		for (off = 0x61; off <= 0x64; off++)
			csr_wr(0x7f000u | off, 0xffffu);
		csr_wr(0x7f065u, 0);
		csr_wr(0x7f011u, 0x0016u);
		csr_wr(0x7f060u, ratio == 4 ? 0x008cu : 0x0008u);
	}
	csr_wr(0x20028u, 1);
	csr_wr(0x2f0a5u, 1);
	csr_wr(0x2f077u, 0);

	if (rdc)
		sample_pg(2);

	/* comparator arming: b5 bit 0 arms b7, then the 5-write sticky clear */
	for (d = 0; d < 4; d++)
		csr_wr(DB_CSR(pb, d, 0xf, 0xb5), edge_mask(0));
	sticky_clear_init(pb);
}

/**
 * Keep the smallest read margins of a rank in the message block
 * (``RxClkDly_Margin_*``, ``VrefDac_Margin_*``; 0 means not yet set).
 *
 * Args:
 *     r: Rank index ``2 * channel + rank``.
 *     mh: Delay margin.
 *     mv: Voltage margin.
 */
static void rddqs_set_margin(unsigned int r, uint8_t mh, uint8_t mv)
{
	static const uint16_t rx_off[4] = {
		MB_RxClkDly_Margin_A0, MB_RxClkDly_Margin_A1,
		MB_RxClkDly_Margin_B0, MB_RxClkDly_Margin_B1,
	};
	static const uint16_t vr_off[4] = {
		MB_VrefDac_Margin_A0, MB_VrefDac_Margin_A1,
		MB_VrefDac_Margin_B0, MB_VrefDac_Margin_B1,
	};
	uint8_t cur_h = mb_rd8(rx_off[r]), cur_v = mb_rd8(vr_off[r]);

	if (!cur_h || mh < cur_h)
		mb_wr8(rx_off[r], mh);
	if (!cur_v || mv < cur_v)
		mb_wr8(vr_off[r], mv);
}

/**
 * Commit triad after an inner-delay write (experiment 080, answer AN2).
 */
static void commit_inner(void)
{
	csr_wr(0x20028u, 1);
	csr_wr(0x2f0a5u, 1);
	csr_wr(0x2f077u, 0);
}

/**
 * Stream ``b7``/``b8`` of every lane of every dbyte.
 *
 * Args:
 *     pb: Pstate bank offset.
 *     tag: Log tag.
 *     shot: Shot number, in the high half of the first word.
 */
static void log_rdc_counts(uint32_t pb, unsigned int tag, unsigned int shot)
{
	for (unsigned int d = 0; d < 4; d++) {
		uint32_t b[NLANES];

		for (unsigned int l = 0; l < NLANES; l++)
			b[l] = ((uint32_t)csr_rd(DB_CSR(pb, d, l, 0xb7)) << 16) |
			       csr_rd(DB_CSR(pb, d, l, 0xb8));
		log_words(0, LOG_ID_ASSERT, 11, tag, (shot << 16) | d,
			  b[0], b[1], b[2], b[3], b[4], b[5], b[6], b[7], b[8]);
	}
}

/**
 * Read back both ACSM ranges of the RDC diagnostic (the 20 MRW slots at 0
 * and the 18 RDC slots at 200) through the gate, after the last write
 * (answer AN3).
 *
 * Args:
 *     ps: Pstate offset.
 *     rank: Rank.
 *     shot: Shot number (4 = all-zero pattern MRWs, else all ones).
 *
 * Returns:
 *     Number of halfwords that differ (logged with tag ``0x35e + rank``).
 */
static unsigned int check_rdc_sram(uint8_t ps, unsigned int rank, unsigned int shot)
{
	uint16_t s37 = csr_rd(0x20037u), s41 = csr_rd(0x20041u + ps);
	uint16_t s2a = csr_rd(0x2002au);
	unsigned int i, k, bad = 0, first = 0, pair = 0;

	csr_wr(0x20041u + ps, 0);
	csr_wr(0x2002au, 0);
	csr_wr(0x20037u, s37 | 0x40u);
	for (i = 0; i < 38; i++) {
		uint16_t words[4];
		unsigned int slot = i < 20 ? i : 200 + i - 20;

		if (i >= 20)
			acsm_rdc_slot(i - 20, 1u << rank, words);
		else if (shot == 4)
			acsm_rdc_zero_slot(i, 1u << rank, words);
		else
			acsm_rdc_ones_slot(i, 1u << rank, words);
		for (k = 0; k < 4; k++) {
			unsigned int idx = 4 * slot + k;
			uint16_t got = rd16(ACSM_SRAM_ARC + 2 * idx);

			if (got != words[k] && bad++ == 0) {
				first = 0x41000u + idx;
				pair = ((uint32_t)words[k] << 16) | got;
			}
		}
	}
	csr_wr(0x20037u, s37);
	csr_wr(0x2002au, s2a);
	csr_wr(0x20041u + ps, s41);
	log_words(0, LOG_ID_ASSERT, 5, 0x35eu + rank, shot, bad, first, pair);
	return bad;
}

/**
 * Stream the RxEn gate and detector CSRs of every dbyte (``020``, ``021``,
 * ``aa``, ``56``, ``a7``, ``b0``, ``b1``, ``b3``, ``b4``).
 *
 * Args:
 *     pb: Pstate bank offset.
 *     tag: Log tag.
 *     shot: Shot number.
 */
static void log_rxen_boundary(uint32_t pb, unsigned int tag, unsigned int shot)
{
	for (unsigned int d = 0; d < 4; d++) {
		uint32_t db = DB_CSR(pb, d, 0, 0);

		log_words(0, LOG_ID_ASSERT, 11, tag, (shot << 16) | d,
			  csr_rd(db + 0x20), csr_rd(db + 0x21), csr_rd(db + 0xaa),
			  csr_rd(db + 0x56), csr_rd(db + 0xa7), csr_rd(db + 0xb0),
			  csr_rd(db + 0xb1), csr_rd(db + 0xb3), csr_rd(db + 0xb4));
	}
}

/**
 * Pulse the DevInit step 3.6 calibration of every dbyte and derive the RDC
 * window start from ``0x01<d>0ad`` (``k``), ``d[k]`` and ``d5``
 * (:c:func:`rdc_linear_start`).
 *
 * Args:
 *     pb: Pstate bank offset.
 *     rank: Rank, for the log tags.
 *     active: Dbyte mask for the selected rank.
 *     base: Receives the window start of each active dbyte.
 *
 * Returns:
 *     0, or -1 when a calibration is invalid.
 */
int rddqs_measure_bases(uint32_t pb, unsigned int rank, unsigned int active, int *base)
{
	unsigned int d, k;

	for (d = 0; d < 4; d++) {
		uint32_t ac = DB_CSR(0, d, 0, 0xac);
		uint16_t v, idx, dk, d5;
		uint16_t before[6], after[6];

		if (!(active & (1u << d)))
			continue;
		v = csr_rd(ac);

		for (k = 0; k < 6; k++)
			before[k] = csr_rd(DB_CSR(k == 5 ? 0 : pb, d, 0, 0xd0u + k));

		csr_wr(ac, v | 1u);
		csr_wr(ac, v & ~1u);
		idx = csr_rd(DB_CSR(pb, d, 0, 0xad));
		dk = idx < 5 ? csr_rd(DB_CSR(pb, d, 0, 0xd0u + idx)) : 0;
		d5 = csr_rd(DB_CSR(0, d, 0, 0xd5));
		for (k = 0; k < 6; k++)
			after[k] = csr_rd(DB_CSR(k == 5 ? 0 : pb, d, 0, 0xd0u + k));
		log_words(0, LOG_ID_ASSERT, 8, 0x364u + rank, d,
			  before[0], before[1], before[2], before[3], before[4], before[5]);
		log_words(0, LOG_ID_ASSERT, 8, 0x366u + rank, d,
			  after[0], after[1], after[2], after[3], after[4], after[5]);
		base[d] = rdc_linear_start(idx, dk, d5);
		log_words(0, LOG_ID_ASSERT, 6, 0x360u + rank, d, idx, dk, d5, base[d]);
		if (base[d] < 0)
			return -1;
	}
	return 0;
}

/**
 * Comparator diagnostic: with the delays set inside the window, alternate
 * all-ones and all-zero RDC patterns (MRWs) and expected words, compare
 * rising then falling beats, and stream the counters around each launch.
 * Restores the pattern generator, the MRs, ``b5`` and the delays.
 *
 * Args:
 *     pb: Pstate bank offset.
 *     ps: Pstate offset.
 *     shift: From :c:func:`delay_shift`.
 *     rep: Extra launches per point (``0x020027`` value, run as separate launches).
 *     stop: Last slot of the RDC burst.
 *     rank: Rank.
 *
 * Returns:
 *     0, or -1 on an ACSM error, an SRAM mismatch or a wrong expected word.
 */
static int cmp_probe(uint32_t pb, uint8_t ps, uint8_t shift, uint16_t rep,
		     uint16_t stop, unsigned int rank)
{
	static uint16_t saved[4][NLANES][4];
	static uint16_t saved_b5[4][NLANES];
	static uint16_t pg[NLANES][8];
	int base[4];
	unsigned int cs = 1u << rank;
	uint32_t polls = 0;
	unsigned int d, l, x, k;
	int rc = 0;

	if (rddqs_measure_bases(pb, rank, 15u, base))
		return -1;
	log_words(0, LOG_ID_ASSERT, 11, 0x362u + rank, csr_rd(0x70011), csr_rd(0x70060),
		  csr_rd(0x70061), csr_rd(0x70062), csr_rd(0x70063), csr_rd(0x70064),
		  csr_rd(0x70065), csr_rd(0x700d6), csr_rd(0x700d7),
		  ((uint32_t)csr_rd(0x70024) << 16) | csr_rd(0x70124));
	for (d = 0; d < 4; d++) {
		for (l = 0; l < NLANES; l++)
			for (k = 0; k < 2; k++) {
				saved[d][l][k] = csr_rd(DB_CSR(pb, d, l, 0x10u + rank + 2*k));
				saved[d][l][2+k] = csr_rd(DB_CSR(pb, d, l, 0x4eu + k));
			}
		log_words(0, LOG_ID_ASSERT, 7, 0x378u + rank, d,
			  saved[d][0][0], saved[d][0][1], csr_rd(DB_CSR(pb, d, 0, 0x4e)),
			  csr_rd(DB_CSR(pb, d, 0, 0x4f)), csr_rd(DB_CSR(pb, d, 0, 0xb5)));
	}
	for (l = 0; l < NLANES; l++)
		for (k = 0; k < 8; k++)
			pg[l][k] = csr_rd(0x70024u + (l << 8) + k);
	for (d = 0; d < 4; d++)
		for (k = 0; k < 2; k++)
			csr_wr(DB_CSR(pb, d, 0xf, 0x10u + rank + 2*k),
			       rdc_pack_delay(base[d] + 36));
	commit_inner();
	for (d = 0; d < 4; d++)
		for (l = 0; l < NLANES; l++)
			saved_b5[d][l] = csr_rd(DB_CSR(pb, d, l, 0xb5));
	for (x = 0; x < 12; x++) {
		unsigned int bad = 0, lane_mask = 0;
		uint16_t expected = (x & 2u) ? 0xffffu : 0;

		if (x % 4 == 0) {
			csr_wr(0x20022u + ps, 0);
			csr_wr(0x20023u + ps, 0);
			if (acsm_load_gen(ps, 0, 20, x != 4 ? acsm_rdc_ones_slot :
					  acsm_rdc_zero_slot, cs) ||
			    check_rdc_sram(ps, rank, x) ||
			    acsm_run_oneshot(ps, 0, 19, 0, shift, &polls)) {
				rc = -1;
				break;
			}
			/* AN3: sample the MRW configuration before switching to RDC. */
			log_words(0, LOG_ID_ASSERT, 11, 0x35cu + rank, x,
				  csr_rd(0x20022u + ps), csr_rd(0x20023u + ps), csr_rd(0x20027u),
				  csr_rd(0x20041u + ps), csr_rd(0x20042u), csr_rd(0x20044u),
				  csr_rd(0x2003du + ps), csr_rd(0x2003eu + ps), csr_rd(0x2003fu + ps));
		}
		/* Switch the comparator reference halfway through each MRW block. */
		if (x % 2 == 0) {
			csr_wr(0x7f065u, 0);
			for (k = 0; k < 8; k++)
				csr_wr(0x70f24u + k, expected);
			csr_wr(0x7f065u, 0x1ff);
			csr_wr(0x7f060u, 0x85);
		}
		/* Compare each reference on rising then falling beats. */
		pulse_2f0a0(shift);
		for (d = 0; d < 4; d++)
			csr_wr(DB_CSR(pb, d, 0xf, 0xb5), edge_mask(x & 1u));
		if (x % 4 == 0) {
			csr_wr(0x20022u + ps, 200);
			csr_wr(0x20023u + ps, stop);
		}
		for (l = 0; l < NLANES; l++)
			for (k = 0; k < 8; k++)
				if (csr_rd(0x70024u + (l << 8) + k) != expected) {
					bad++;
					lane_mask |= 1u << l;
				}
		log_words(0, LOG_ID_ASSERT, 5, 0x354u + rank, x, bad, lane_mask, expected);
		log_words(0, LOG_ID_ASSERT, 6, 0x356u + rank, x,
			  csr_rd(0x20072u), csr_rd(0x20073u), csr_rd(0x2007eu), csr_rd(0x2007au));
		if (bad) {
			rc = -1;
			break;
		}
		if (x % 4 == 0)
			log_rxen_boundary(pb, 0x3a0u + rank, x);
		log_rdc_counts(pb, 0x358u + rank, x);
		sticky_clear(pb);
		log_rdc_counts(pb, 0x35au + rank, x);
		/* r168: retain one counter window across separate RDC launches. */
		polls = 0;
		for (unsigned int shot = 0; shot <= rep; shot++) {
			uint32_t elapsed = 0;

			rc = acsm_run_oneshot(ps, 200, stop, 0, shift, &elapsed);
			polls += elapsed;
			if (rc)
				break;
		}
		log_words(0, LOG_ID_ASSERT, 5, 0x350u + rank, x, bad, polls, rep);
		if (rc)
			break;
		log_rdc_counts(pb, 0x352u + rank, x);
		if (x % 4 == 0)
			log_rxen_boundary(pb, 0x3a2u + rank, x);
	}
	for (l = 0; l < NLANES; l++)
		for (k = 0; k < 8; k++)
			csr_wr(0x70024u + (l << 8) + k, pg[l][k]);
	csr_wr(0x7f060u, 0x85);
	csr_wr(0x20022u + ps, 0);
	csr_wr(0x20023u + ps, 0);
	if (acsm_load_gen(ps, 0, 20, acsm_rdc_mrw_slot, cs) ||
	    acsm_run_oneshot(ps, 0, 19, 0, shift, &polls))
		rc = -1;
	for (d = 0; d < 4; d++)
		for (l = 0; l < NLANES; l++)
			csr_wr(DB_CSR(pb, d, l, 0xb5), saved_b5[d][l]);
	sticky_clear(pb);
	for (d = 0; d < 4; d++)
		for (l = 0; l < NLANES; l++) {
			for (k = 0; k < 2; k++) {
				csr_wr(DB_CSR(pb, d, l, 0x10u + rank + 2*k), saved[d][l][k]);
				csr_wr(DB_CSR(pb, d, l, 0x4eu + k), saved[d][l][2+k]);
			}
		}
	timer_delay_us(1);
	commit_inner();
	return rc;
}

/**
 * Capture the AN21 P0 state before the first rising Pattern 4 launch.
 * Tags 0x4a0 through 0x4a5 carry master, generator and dbyte controls.
 * Check every pattern word and lane select against the expected value.
 *
 * Args:
 *     pb: Pstate bank offset.
 */
static void rdc_snapshot(uint32_t pb)
{
	unsigned int bad = 0;

	log_words(0, LOG_ID_ASSERT, 9, 0x4a0u, csr_rd(0x20015), csr_rd(0x20022),
		  csr_rd(0x20023), csr_rd(0x2002a), csr_rd(0x20041), csr_rd(0x20042),
		  csr_rd(0x20044), csr_rd(0x2006e));
	log_words(0, LOG_ID_ASSERT, 9, 0x4a1u, csr_rd(0x20072), csr_rd(0x20073),
		  csr_rd(0x2007a), csr_rd(0x2007e), csr_rd(0x20079), csr_rd(0x200c0),
		  csr_rd(0x200c1), csr_rd(0x30084));
	for (unsigned int l = 0; l < 9; l++)
		for (unsigned int k = 0x24; k <= 0x2b; k++)
			bad += csr_rd(0x70000u | (l << 8) | k) != (l & 1 ? 0x5ac9 : 0xa536);
	log_words(0, LOG_ID_ASSERT, 11, 0x4a2u, csr_rd(0x70011), csr_rd(0x70060),
		  csr_rd(0x70061), csr_rd(0x70062), csr_rd(0x70063), csr_rd(0x70064),
		  csr_rd(0x70065), csr_rd(0x700d6), csr_rd(0x700d7), bad);
	for (unsigned int d = 0; d < 4; d++) {
		uint32_t a = DB_CSR(pb, d, 0, 0);
		unsigned int mismatch = 0;

		for (unsigned int l = 0; l < 9; l++) {
			mismatch += csr_rd(a | (l << 8) | 0xbe) != (l == 0);
			mismatch += csr_rd(a | (l << 8) | 0xb5) != 0x2801;
		}
		log_words(0, LOG_ID_ASSERT, 10, 0x4a3u, d, csr_rd(a | 1), csr_rd(a | 5),
			  csr_rd(a | 9), csr_rd(a | 10), csr_rd(a | 11), csr_rd(a | 0x56),
			  csr_rd(a | 0x20), csr_rd(a | 0x21));
		log_words(0, LOG_ID_ASSERT, 10, 0x4a4u, d, csr_rd(a | 0x80), csr_rd(a | 0x81),
			  csr_rd(a | 0x82), csr_rd(a | 0x83), csr_rd(a | 0x84), csr_rd(a | 0x85),
			  csr_rd(a | 0x86), csr_rd(a | 0x87));
		log_words(0, LOG_ID_ASSERT, 10, 0x4a5u, d, csr_rd(a | 0xa7), csr_rd(a | 0xb0),
			  csr_rd(a | 0xb1), csr_rd(a | 0xb3), csr_rd(a | 0xb4), csr_rd(a | 0xb9),
			  csr_rd(a | 0xba), mismatch);
	}
}

/**
 * Scan one beat edge of active dbytes in parallel with VrefDAC offsets
 * 0, -8, 8 and 16 from the seed (clamped to 0..127), delay over the 128-point RDC
 * window, and keep the widest error-free window per lane (answer AN2: a
 * flat all-pass row cannot establish an eye).
 *
 * Args:
 *     pb: Pstate bank offset.
 *     ps: Pstate offset.
 *     shift: From :c:func:`delay_shift`.
 *     rep: Burst repeat count.
 *     rank: Rank.
 *     active: Mask of populated dbytes for this rank.
 *     pass: 0 rising (``4e``, ``0x10 + rank``), 1 falling (``4f``, ``0x12 + rank``).
 *
 * Returns:
 *     0 when every lane has a window, 1 when some lane has none, -1 on an
 *     error.
 */
static int scan_edge(uint32_t pb, uint8_t ps, uint8_t shift, uint16_t rep,
		     unsigned int rank, unsigned int pass, unsigned int active)
{
	static struct eye_row rows[4][NMAIN];
	static uint16_t seed[4][NMAIN], best_v[4][NMAIN], best_t[4][NMAIN];
	static uint8_t width[4][NMAIN];
	static uint16_t first[4][NMAIN], center[4][NMAIN], dac[4][NMAIN];
	static const int offsets[] = { 0, -8, 8, 16 };
	unsigned int vr = 0x4eu + pass, tr = 0x10u + rank + 2u * pass;
	unsigned int d, l, x, v, failed = 0;
	unsigned int first_db = active & 3u ? 0 : 2, end_db = active & 12u ? 4 : 2;
	uint32_t polls;

	for (d = first_db; d < end_db; d++)
		for (l = 0; l < NMAIN; l++) {
			seed[d][l] = csr_rd(DB_CSR(pb, d, l, vr));
			best_v[d][l] = seed[d][l];
			best_t[d][l] = csr_rd(DB_CSR(pb, d, l, tr));
			width[d][l] = 0;
		}
	for (v = 0; v < sizeof(offsets) / sizeof(offsets[0]); v++) {
		uint16_t min_err[4] = { 0xffff, 0xffff, 0xffff, 0xffff };
		unsigned int invalid = 0, bad_v = 0, bad_t = 0;
		uint32_t tap_change = 0, vref_change = 0;

		for (d = first_db; d < end_db; d++)
			for (l = 0; l < NMAIN; l++) {
				int candidate = seed[d][l] + offsets[v];

				dac[d][l] = candidate < 0 ? 0 : (candidate > 127 ? 127 : candidate);
				csr_wr(DB_CSR(pb, d, l, vr), dac[d][l]);
				eye_row_clear(&rows[d][l]);
			}
		settle_vref();
		for (d = first_db; d < end_db; d++)
			for (l = 0; l < NMAIN; l++)
				bad_v += csr_rd(DB_CSR(pb, d, l, vr)) != dac[d][l];
		csr_wr(DB_CSR(pb, 0xf, 0, 1), 0);
		for (d = first_db; d < end_db; d++)
			csr_wr(DB_CSR(pb, d, 0xf, tr), rdc_pack_delay(delay_base[d]));
		pulse_2f0a0(shift);
		for (d = first_db; d < end_db; d++)
			csr_wr(DB_CSR(pb, d, 0xf, 0xb5), edge_mask(pass));
		sticky_clear(pb);
		for (x = 0; x < EYE_MAX_DELAY; x++) {
			for (d = first_db; d < end_db; d++)
				for (l = 0; l < NMAIN; l++)
					bad_t += csr_rd(DB_CSR(pb, d, l, tr)) !=
						 rdc_pack_delay(delay_base[d] + x);
			if (!ps && !pb && !rank && !pass && !v && !x) {
				csr_wr(0x20022u, 200);
				csr_wr(0x20023u, 217);
				rdc_snapshot(pb);
			}
			if (acsm_run_oneshot(ps, 200, 217, rep, shift, &polls))
				return -1;
			if (x + 1 < EYE_MAX_DELAY)
				for (d = first_db; d < end_db; d++)
					csr_wr(DB_CSR(pb, d, 0xf, tr),
					       rdc_pack_delay(delay_base[d] + x + 1));
			for (d = first_db; d < end_db; d++)
				for (l = 0; l < NMAIN; l++) {
					uint16_t err = csr_rd(DB_CSR(pb, d, l, 0xb7));
					uint16_t ok = csr_rd(DB_CSR(pb, d, l, 0xb8));

					if (err + ok != (rep + 1u) * 64u) {
						invalid++;
						continue;
					}
					if (!x)
						first[d][l] = err;
					else if (err != first[d][l])
						tap_change |= 1u << (d * NMAIN + l);
					if (x == 64) {
						if (!v)
							center[d][l] = err;
						else if (err != center[d][l])
							vref_change |= 1u << (d * NMAIN + l);
					}
					if (err < min_err[d])
						min_err[d] = err;
					if (!err)
						eye_row_set(&rows[d][l], x);
				}
			sticky_clear(pb);
		}
		log_words(0, LOG_ID_ASSERT, 6, 0x428u + rank * 2 + pass, v,
			  bad_v, bad_t, tap_change, vref_change);
		invalid += bad_v + bad_t;
		log_words(0, LOG_ID_ASSERT, 7, 0x420u + rank * 2 + pass, v,
			  invalid, min_err[0], min_err[1], min_err[2], min_err[3]);
		for (d = first_db; d < end_db; d++)
			for (l = 0; l < NMAIN; l++) {
				struct eye_win w = eye_longest_run(&rows[d][l], EYE_MAX_DELAY);
				int n = w.right - w.left + 1;

				if (!invalid && n >= 3 && n < EYE_MAX_DELAY && n > width[d][l]) {
					width[d][l] = n;
					best_t[d][l] = rdc_pack_delay(delay_base[d] + eye_win_center(w));
					best_v[d][l] = dac[d][l];
				}
			}
	}
	for (d = first_db; d < end_db; d++) {
		unsigned int missing = 0;

		for (l = 0; l < NMAIN; l++) {
			if (!width[d][l])
				missing |= 1u << l;
			csr_wr(DB_CSR(pb, d, l, vr), best_v[d][l]);
			csr_wr(DB_CSR(pb, d, l, tr), best_t[d][l]);
		}
		log_words(0, LOG_ID_ASSERT, 4, 0x424u + rank * 2 + pass, d, missing,
			  csr_rd(DB_CSR(pb, d, 0, 0xb5)));
		failed |= missing;
	}
	settle_vref();
	return failed != 0;
}

/**
 * Step the active rank's RxEn gate ``0x01<d>0<0x20+rank>`` by ``-6..+6`` x 32
 * and scan both edges at each step, restoring the delays and the gate
 * afterwards: a probe never retains a result (run r159).
 *
 * Args:
 *     pb: Pstate bank offset.
 *     ps: Pstate offset.
 *     shift: From :c:func:`delay_shift`.
 *     rep: Burst repeat count.
 *     rank: Rank.
 *
 * Returns:
 *     0, or -1 on an error or a gate read-back mismatch.
 */
static int gate_probe(uint32_t pb, uint8_t ps, uint8_t shift, uint16_t rep,
		      unsigned int rank)
{
	static uint16_t taps[4][NLANES][2];
	uint16_t gate[4];
	unsigned int d, l, pass, step, reg = 0x20u + rank;
	int rc = 0;

	for (d = 0; d < 4; d++) {
		gate[d] = csr_rd(DB_CSR(pb, d, 0, reg));
		for (l = 0; l < NLANES; l++)
			for (pass = 0; pass < 2; pass++)
				taps[d][l][pass] = csr_rd(DB_CSR(pb, d, l, 0x10u + rank + 2 * pass));
	}
	for (step = 0; step <= 12 && !rc; step++) {
		int delta = ((int)step - 6) * 32;

		for (d = 0; d < 4; d++) {
			int candidate = gate[d] + delta;

			if (candidate < 0 || candidate > 0xfff) {
				rc = -1;
				break;
			}
			csr_wr(DB_CSR(pb, d, 0, reg), candidate);
		}
		commit_inner();
		for (d = 0; d < 4; d++)
			if (csr_rd(DB_CSR(pb, d, 0, reg)) != gate[d] + delta)
				rc = -1;
		log_words(0, LOG_ID_ASSERT, 4, 0x430u + rank, step, delta, rc);
		for (pass = 0; pass < 2 && !rc; pass++)
			if (scan_edge(pb, ps, shift, rep, rank, pass, 15u) < 0)
				rc = -1;
		for (d = 0; d < 4; d++)
			for (l = 0; l < NLANES; l++)
				for (pass = 0; pass < 2; pass++)
					csr_wr(DB_CSR(pb, d, l, 0x10u + rank + 2 * pass),
					       taps[d][l][pass]);
	}
	for (d = 0; d < 4; d++)
		csr_wr(DB_CSR(pb, d, 0, reg), gate[d]);
	commit_inner();
	for (d = 0; d < 4; d++)
		if (csr_rd(DB_CSR(pb, d, 0, reg)) != gate[d])
			rc = -1;
	log_words(0, LOG_ID_ASSERT, 3, 0x432u + rank, step, rc);
	return rc;
}

/** Raw lane words before launch, after done and after freeze, both banks. */
static uint32_t fifo_state[3][4][2][8];

/**
 * Capture both banks without mailbox traffic during the MRR.
 *
 * Args:
 *     pb: Pstate bank offset.
 *     active: Dbyte mask.
 *     phase: 0 before launch, 1 after done, 2 after freeze.
 */
static void fifo_sample(uint32_t pb, unsigned int active, unsigned int phase)
{
	for (unsigned int d = 0; d < 4; d++) {
		if (!(active & (1u << d)))
			continue;
		for (unsigned int bank = 0; bank < 2; bank++)
			for (unsigned int l = 0; l < 8; l++) {
				uint32_t a = DB_CSR(pb, d, l, 0);
				uint32_t ptr = csr_rd(a + 0x70 + bank);

				fifo_state[phase][d][bank][l] = (ptr << 16) |
					csr_rd(a + 0x73 + bank);
			}
	}
}

/**
 * Sample all 64 absolute FIFO positions in both banks. Tags 0x4b8
 * and 0x4b9 carry the key, starting position and eight words of four
 * consecutive bytes each, lowest position in the low byte.
 * Tags 0x4b2 through 0x4b7 carry raw pointer and data halfwords,
 * ordered by phase then bank.
 *
 * Args:
 *     pb: Pstate bank offset.
 *     active: Dbyte mask.
 *     key: Rank, pattern phase and MR index in the high three bytes.
 *
 * Returns:
 *     Primary position 32 on D0 and D2, packed low byte first.
 */
static uint16_t mrr_fifo(uint32_t pb, unsigned int active, uint32_t key)
{
	uint32_t data[4][2][16] = { 0 };

	for (unsigned int d = 0; d < 4; d++)
		if (active & (1u << d))
			csr_wr(DB_CSR(pb, d, 0, 0x72), 0x300);
	fifo_sample(pb, active, 2);
	for (unsigned int d = 0; d < 4; d++) {
		uint32_t a = DB_CSR(pb, d, 0, 0);

		if (!(active & (1u << d)))
			continue;
		for (unsigned int b = 0; b < 64; b++) {
			csr_wr(a + 0x72, 0xc0u | b);
			settle_vref();
			for (unsigned int l = 0; l < 8; l++) {
				unsigned int bit = (csr_rd(a + 0x80 + l) & 7u) + 8 * (b % 4);

				for (unsigned int bank = 0; bank < 2; bank++)
					data[d][bank][b / 4] |=
						(csr_rd(a + (l << 8) + 0x73 + bank) & 1u) << bit;
			}
		}
		csr_wr(a + 0x72, 0);
	}
	for (unsigned int d = 0; d < 4; d++) {
		if (!(active & (1u << d)))
			continue;
		for (unsigned int bank = 0; bank < 2; bank++) {
			for (unsigned int half = 0; half < 2; half++) {
				uint32_t *v = &data[d][bank][half * 8];

				log_words(0, LOG_ID_ASSERT, 11, 0x4b8u + bank, key | d, half * 32,
					  v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7]);
			}
			for (unsigned int phase = 0; phase < 3; phase++) {
				uint32_t *w = fifo_state[phase][d][bank];

				log_words(0, LOG_ID_ASSERT, 10, 0x4b2u + 2 * phase + bank, key | d,
					  w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7]);
			}
		}
	}
	return (data[0][0][8] & 0xffu) | ((data[2][0][8] & 0xffu) << 8);
}

/**
 * Write MR14 at full speed and allow VrefDQ to settle (AN27).
 *
 * Args:
 *     ps: Pstate offset.
 *     shift: DFI delay shift.
 *     cs: Single rank select.
 *     value: MR14 operand.
 *
 * Returns:
 *     Zero on success, -1 on a clock mismatch, SRAM error or timeout.
 */
static int write_mr14(uint8_t ps, uint8_t shift, unsigned int cs, uint8_t value)
{
	uint16_t w[16];
	uint32_t polls;

	if (csr_rd(0x20042u) || csr_rd(0x20044u))
		return -1;
	acsm_pack_mrw(cs, 14, value, w);
	w[3] = w[7] = acsm_cs_hw3(cs);
	acsm_pack_nop(15, w + 8);
	if (acsm_load_slots(ps, 0, w, 4) ||
	    acsm_run_oneshot(ps, 0, 3, 0, shift, &polls))
		return -1;
	timer_delay_us(1);
	return 0;
}

/**
 * Compare the last FIFO pattern against zero and one without another MRW.
 * Restore the Pattern 4 reference and FIFO capture mode on either exit.
 *
 * Args:
 *     pb: Pstate bank offset.
 *     ps: Pstate offset.
 *     shift: DFI delay shift.
 *     rank: Rank index for the log tag.
 *     phase: Pattern index, 1 through 4.
 *
 * Returns:
 *     Zero on completion, -1 on a failed RDC launch.
 */
static int fifo_compare(uint32_t pb, uint8_t ps, uint8_t shift,
			unsigned int rank, unsigned int phase)
{
	uint32_t cap = 0x20007u + ps, polls;
	uint16_t saved = csr_rd(cap);
	int rc = 0;

	csr_wr(cap, saved & 0xfeffu);
	acsm_delay_dfi_clks(20, shift);
	csr_wr(0x20041u + ps, 0);
	for (unsigned int ref = 0; ref < 2; ref++) {
		for (unsigned int k = 0; k < 8; k++)
			csr_wr(0x70f24u + k, ref ? 0xffff : 0);
		csr_wr(0x7f060u, 0x85);
		pulse_2f0a0(shift);
		sticky_clear(pb);
		for (unsigned int shot = 0; shot < 16; shot++) {
			rc = acsm_run_oneshot(ps, 200, 217, 0, shift, &polls);
			if (rc)
				break;
		}
		if (rc)
			break;
		log_rdc_counts(pb, 0x4bau + rank, 2 * phase + ref);
	}
	for (unsigned int l = 0; l < NLANES; l++)
		for (unsigned int k = 0; k < 8; k++)
			csr_wr(0x70024u + (l << 8) + k, l & 1 ? 0x5ac9 : 0xa536);
	csr_wr(0x7f060u, 0x85);
	csr_wr(0x20041u + ps, 1);
	csr_wr(cap, saved);
	return rc ? -1 : 0;
}

/**
 * Read IDs, MR16 and MR14. Toggle MR14 only after two matching baseline
 * reads on all active lower bytes. Restore before RDC, then prime with MR8.
 * Launch each of the five pattern MRWs separately with a 1 us wait.
 * Capture two consecutive RDC bursts after each pattern (00, ff, 00,
 * Pattern 4). Tags 12–19 follow launch order with a zero MA field.
 * Reset before even RDC tags only. Keep the same 32-clock wait and
 * 1f00a gating for the second capture of each pair.
 *
 * Args:
 *     pb: Pstate bank offset.
 *     ps: Pstate offset.
 *     shift: DFI delay shift.
 *     rank: Rank index.
 *     active: Populated dbyte mask for this rank.
 *
 * Returns:
 *     Zero after all captures, -1 on SRAM mismatch or timeout.
 */
static int mrr_sequence(uint32_t pb, uint8_t ps, uint8_t shift, unsigned int rank,
		     unsigned int active)
{
	unsigned int cs = 1u << rank;
	uint16_t w[18 * 4];
	uint32_t polls;

	/* AN25: synchronize WCK before MRR, preserving the RDC tail and rank flags. */
	for (unsigned int slot = 0; slot < 18; slot++)
		acsm_rdc_slot(slot, cs, w + 4 * slot);
	w[9 * 4 + 2] = 0x00d0;
	w[10 * 4 + 1] = 3;
	for (unsigned int phase = 0; phase < 6; phase++) {
		unsigned int rdc = phase > 0 && phase < 5;
		static const uint8_t reads[] = { 8, 8, 5, 5, 8, 5, 16, 16, 14, 14, 14, 14, 14, 14 };
		static const uint8_t post[] = { 8, 8, 16, 14 };
		unsigned int count = rdc ? 2 : (phase ? sizeof(post) : sizeof(reads));
		uint16_t mask = ((active & 1) ? 0xff : 0) | ((active & 4) ? 0xff00 : 0);
		int baseline = mask != 0, changed = 0;

		if (rdc) {
			void (*slot)(unsigned int, unsigned int, uint16_t *) =
				phase == 4 ? acsm_rdc_mrw_slot :
				phase == 2 ? acsm_rdc_ones_slot : acsm_rdc_zero_slot;

			if (csr_rd(0x20042u) || csr_rd(0x20044u))
				return -1;
			for (unsigned int base = 0; base < 20; base += 4) {
				uint16_t burst[16];

				for (unsigned int j = 0; j < 4; j++)
					slot(base + j, cs, burst + 4 * j);
				if (acsm_load_slots(ps, 0, burst, 4) ||
				    acsm_run_oneshot(ps, 0, 3, 0, shift, &polls))
					return -1;
				timer_delay_us(1);
			}
		}
		for (unsigned int i = 0; i < count; i++) {
			unsigned int ma = rdc ? 0 : phase ? post[i] : reads[i];
			unsigned int tag = rdc ? 12 + 2 * (phase - 1) + i :
					   phase ? 48 + i : i < 6 ? 4 + i : 34 + i;
			unsigned int start = rdc ? 200 : 0;
			uint32_t key = (rank << 24) | (tag << 16) | (ma << 8);
			int rc;

			if (!phase && i == 10) {
				if (!baseline)
					break;
				changed = 1;
				if (write_mr14(ps, shift, cs, 0x29)) {
					write_mr14(ps, shift, cs, 0x28);
					return -1;
				}
			}
			if (!phase && i == 12) {
				if (write_mr14(ps, shift, cs, 0x28))
					return -1;
				changed = 0;
			}
			w[10 * 4] = (cs << 14) | (ma << 7) | 0x18;
			/* AN26: only MRR requires 1f00a low during capture. */
			csr_wr(pb | 0x1f00au, rdc);
			if (!rdc || !i)
				pulse_2f0a0(shift);
			else
				acsm_delay_dfi_clks(32, shift);
			csr_wr(0x20022u + ps, 0);
			csr_wr(0x20023u + ps, 0);
			rc = rdc ? acsm_load_gen(ps, start, 18, acsm_rdc_slot, cs) :
				     acsm_load_slots(ps, start, w, 18);
			if (!rc) {
				fifo_sample(pb, active, 0);
				rc = acsm_run_oneshot(ps, start, start + 17, 0, shift, &polls);
				fifo_sample(pb, active, 1);
			}
			csr_wr(pb | 0x1f00au, 1);
			if (rc) {
				if (changed)
					write_mr14(ps, shift, cs, 0x28);
				return -1;
			}
			uint16_t sample = mrr_fifo(pb, active, key);

			if (!phase && (i == 8 || i == 9))
				baseline &= (sample & mask) == (0x2828 & mask);
			if (!phase && i == 13 && (sample & mask) != (0x2828 & mask))
				return -1;
		}
		if (rdc && fifo_compare(pb, ps, shift, rank, phase))
			return -1;
	}
	return 0;
}

/**
 * Enable AN24 capture for MRR and the independent RDC control.
 * Clear the capture bit and restore the sequencer even on timeout.
 *
 * Args:
 *     pb: Pstate bank offset.
 *     ps: Pstate offset.
 *     shift: DFI delay shift.
 *     rank: Rank index.
 *     active: Populated dbyte mask.
 *
 * Returns:
 *     Zero on completion, -1 on a failed load or launch.
 */
static int mrr_probe(uint32_t pb, uint8_t ps, uint8_t shift, unsigned int rank,
		     unsigned int active)
{
	uint16_t old41 = csr_rd(0x20041u + ps), old2a = csr_rd(0x2002au + ps);
	uint32_t cap = 0x20007u + ps;
	int rc;

	csr_wr(0x2002au + ps, 1);
	csr_wr(0x20041u + ps, 1);
	csr_wr(cap, csr_rd(cap) | 0x100u);
	rc = mrr_sequence(pb, ps, shift, rank, active);
	csr_wr(cap, csr_rd(cap) & 0xfeffu);
	acsm_delay_dfi_clks(20, shift);
	csr_wr(0x20041u + ps, old41);
	csr_wr(0x2002au + ps, old2a);
	return rc;
}

/**
 * Run the RDC pattern setup and both edge sweeps for each rank.
 *
 * Args:
 *     c: Training context.
 *     pb: Pstate bank offset.
 *     ps: Pstate offset.
 *     shift: From :c:func:`delay_shift`.
 *     rep: Burst repeat count.
 *
 * Returns:
 *     Zero on success, -1 on a missing window, failed launch or diagnostic run.
 */
static int rddqs_1d(struct train_ctx *c, uint32_t pb, uint8_t ps,
		    uint8_t shift, uint16_t rep)
{
	const int diagnostic = RDC_DIAGNOSTIC;
	unsigned int r;
	uint32_t polls = 0;

	for (r = 0; r < 2; r++) {
		unsigned int active = train_dbytes(c, r);

		if (!active)
			continue;
		if (diagnostic == 3) {
			if (MB_GET(DfiFreqRatio) != 4 || (MB_GET(MR20_A0) & 3u) != 2 ||
			    mrr_probe(pb, ps, shift, r, active))
				return -1;
			continue;
		}
		/* AN2: no leading NOP, no MR46, one launch per rank. */
		csr_wr(0x20022u + ps, 0);
		csr_wr(0x20023u + ps, 0);
		if (acsm_load_gen(ps, 0, 20, diagnostic == 1 ? acsm_rdc_ones_slot :
				  acsm_rdc_mrw_slot, 1u << r) ||
		    acsm_run_oneshot(ps, 0, 19, 0, shift, &polls))
			return -1;
		if (acsm_load_gen(ps, 200, 18, acsm_rdc_slot, 1u << r))
			return -1;
		if (diagnostic == 1) {
			if (cmp_probe(pb, ps, shift, rep, 217, r))
				return -1;
			continue;
		}

		if (rddqs_measure_bases(pb, r, active, delay_base))
			return -1;
		if (diagnostic == 2) {
			if (gate_probe(pb, ps, shift, rep, r))
				return -1;
			continue;
		}
		for (unsigned int pass = 0; pass < 2; pass++)
			if (scan_edge(pb, ps, shift, rep, r, pass, active))
				return -1;
	}
	return diagnostic ? -1 : 0;
}

/**
 * Run one read training phase, then restore the comparator and seeds.
 *
 * Args:
 *     c: Training context.
 *     two_d: Zero for the initial or repeated 1D pass, one for 2D refinement.
 *
 * Returns:
 *     ``TRAIN_FAIL`` on an error, when a lane has no eye, or after an optional
 *     1D diagnostic; else ``TRAIN_OK``.
 */
enum train_status rddqs_pass(struct train_ctx *c, int two_d)
{
	uint32_t pb = (c->pstate & 0x80u) ? 0u : (((uint32_t)c->pstate & 1u) << 20);
	uint8_t ps = c->pstate & 0x0fu;
	uint8_t shift = delay_shift(csr_rd(0xc0080u));
	uint8_t ratio = MB_GET(DfiFreqRatio);
	uint16_t rep = acsm_repeat_20027(MB_GET(MsgMisc), MB_GET(BitTimeControl), 1);
	uint16_t t2d = MB_GET(Train2DMisc);
	uint8_t wd = MB_GET(RX2D_Delay_Weight), wv = MB_GET(RX2D_Voltage_Weight);
	uint16_t seed50[4][NLANES], seed51[4][NLANES];
	unsigned int d, l, r, pass, v, x;
	uint32_t polls = 0;
	uint8_t fail_mask = 0;

	for (d = 0; d < 4; d++) {
		for (l = 0; l < NLANES; l++) {
			seed50[d][l] = csr_rd(DB_CSR(pb, d, l, 0x50));
			seed51[d][l] = csr_rd(DB_CSR(pb, d, l, 0x51));
		}
	}

	if (!two_d) {
		rddqs_arm(pb, ps, ratio, c->cs_a, c->cs_b, 1);
		pulse_2f0a0(shift);
		sample_pg(3);
		/* Compare the live AB4 readback with the broadcast setup. */
		for (d = 0; d < 4; d++)
			log_words(0, LOG_ID_ASSERT, 6, 0x490u, d,
				  csr_rd(DB_CSR(pb, d, 0, 0xb9)), csr_rd(DB_CSR(pb, d, 0, 0xba)),
				  csr_rd(0x70060u), csr_rd(0x70065u));
		for (unsigned int i = 0; i < 4; i++)
			log_words(0, LOG_ID_ASSERT, 5, 0x368u + i, pg_samples[i][0],
				  pg_samples[i][1], pg_samples[i][2], pg_samples[i][3]);
		/*
		 * Pattern = 0 writes the pattern into the DRAM write FIFO and reads it
		 * back: no MR31..MR34 writes. The main 8-lane sweep keeps 0x01f001 = 0
		 * and MR46 = 0 (docsClean 2cff13d); lane 8 (DBI) is not trained here.
		 */
		csr_wr(DB_CSR(pb, 0xf, 0, 0x01), 0);

		/* 1D pass */
		if (rddqs_1d(c, pb, ps, shift, rep))
			return TRAIN_FAIL;
	}

	/* 2D passes (even 0x4e then odd 0x4f) */
	if (two_d && !MB_GET(Disable2D)) {
		if (c->freq == 6400 && ratio == 4)
			rep = 0x0f;
		rddqs_arm(pb, ps, ratio, c->cs_a, c->cs_b, 0);
		for (r = 0; r < 2; r++) {
			unsigned int active = train_dbytes(c, r);

			if (!active)
				continue;
			if (rddqs_measure_bases(pb, r, active, delay_base) || acsm_load_burst_p0(ps, 1u << r))
				return TRAIN_FAIL;

			for (pass = 0; pass < 2; pass++) {
				uint8_t reg = pass ? 0x4fu : 0x4eu;

				if (pass == 0) {
					csr_wr(0x7f011u, 0x0016u);
					csr_wr(0x7f060u, ratio == 4 ? 0x008cu : 0x0008u);
				} else {
					csr_wr(0x7f011u, 0x0010u);
					csr_wr(0x7f060u, ratio == 4 ? 0x008cu : 0x000cu);
				}

				for (d = 0; d < 4; d++) {
					unsigned int tr = 0x10u + r + 2u * pass;
					uint16_t vref_seed;

					if (!train_present(c, (d & 2u) + r))
						continue;
					vref_seed = csr_rd(DB_CSR(pb, d, 0, reg));

					for (l = 0; l < NLANES; l++)
						rddqs_eye[l].nrows = 64;

					for (v = 0; v < 64; v++) {
						struct eye_row erow[NLANES];

						csr_wr(DB_CSR(pb, d, 0xf, reg), v * 2u);
						settle_vref();
						csr_wr(DB_CSR(pb, 0xf, 0, 1), 0);
						csr_wr(DB_CSR(pb, d, 0xf, tr), rdc_pack_delay(delay_base[d]));
						pulse_2f0a0(shift);
						csr_wr(DB_CSR(pb, d, 0xf, 0xb5), edge_mask(pass));
						sticky_clear(pb);
						for (l = 0; l < NLANES; l++)
							eye_row_clear(&erow[l]);

						for (x = 0; x < EYE_MAX_DELAY; x++) {
							if (acsm_run_oneshot(ps, ACSM_BURST_ENTRY, ACSM_P0_STOP, rep,
									     shift, &polls))
								return TRAIN_FAIL;
							if (x + 1 < EYE_MAX_DELAY)
								csr_wr(DB_CSR(pb, d, 0xf, tr),
								       rdc_pack_delay(delay_base[d] + x + 1));
							{
								uint16_t err = acsm_fail_mask(pb, d, NMAIN);

								for (l = 0; l < NMAIN; l++) {
									if (!(err & (1u << l)))
										eye_row_set(&erow[l], x);
								}
							}
							sticky_clear(pb);
						}
						for (l = 0; l < NMAIN; l++) {
							struct eye_win w = eye_contour_row(&erow[l], EYE_MAX_DELAY);

							rddqs_eye[l].row[v] = w;
						}
					}

					for (l = 0; l < NMAIN; l++) {
						struct eye_pick p = eye_contour_pick(&rddqs_eye[l],
										     t2d, wd, wv);
						unsigned int mrank = (d < 2) ? r : (2u + r);

						if (!p.found) {
							fail_mask |= (uint8_t)(1u << mrank);
							continue;
						}
						if (r == 0 && d == 0 && l == 0)
							log_words(0, LOG_ID_ASSERT, 5,
								  0x300u + pass, p.d, p.v,
								  p.dm, p.vm);
						eye_stream_contour(ps, (uint8_t)r, (uint8_t)d,
								   (uint8_t)l, &rddqs_eye[l],
								   vref_seed, &p);
						csr_wr(DB_CSR(pb, d, l, tr), rdc_pack_delay(delay_base[d] + p.d));
						csr_wr(DB_CSR(pb, d, l, reg), p.v * 2u);
						settle_vref();
						rddqs_set_margin(mrank, p.dm, p.vm);
					}
				}
			}
		}
	}

	/* Exit sequence (docsClean/07); MR46 stays 0 (no DBI pass ran) */
	csr_wr(DB_CSR(pb, 0xf, 0xf, 0xb5), 0);
	csr_wr(DB_CSR(pb, 0xf, 0, 0xb0), 0);
	csr_wr(DB_CSR(pb, 0xf, 0, 0xb1), 0);
	csr_wr(DB_CSR(pb, 0xf, 0, 0x56), 0);
	csr_wr(0x200c0u, 0);
	csr_wr(0x200c1u, 0);
	csr_wr(0x20079u, 0);
	csr_wr(0x7f011u, (uint16_t)(csr_rd(0x70011u) & ~0x0010u));
	csr_wr(0x200a3u, 1);
	csr_wr(0x200a3u, 0);
	csr_wr(DB_CSR(pb, 0xf, 0, 0x01), 0);
	csr_wr(0x20041u + ps, 0);
	csr_wr(DB_CSR(pb, 0xf, 0, 0x0a), 0);
	pulse_2f0a0(shift);

	if (!(MB_GET(DisableTrainingLoop) & 2u)) {
		for (d = 0; d < 4; d++) {
			for (l = 0; l < NLANES; l++) {
				csr_wr(DB_CSR(pb, d, l, 0x50), seed50[d][l]);
				csr_wr(DB_CSR(pb, d, l, 0x51), seed51[d][l]);
			}
		}
	}

	if (fail_mask) {
		MB_SET(CsTestFail, MB_GET(CsTestFail) | fail_mask);
		return TRAIN_FAIL;
	}
	return TRAIN_OK;
}

/**
 * Run the initial 1D RdDQS pass before duty-cycle adjustment.
 *
 * Args:
 *     c: Training context.
 *
 * Returns:
 *     TRAIN_OK on success or TRAIN_FAIL on an invalid eye or launch.
 */
enum train_status stage_rddqs(struct train_ctx *c)
{
	return rddqs_pass(c, 0);
}
