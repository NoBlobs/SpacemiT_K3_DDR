// SPDX-License-Identifier: GPL-2.0-or-later
/* Copyright (C) 2026 Thalles Campagnani */
/**
 * DevInit (``SequenceCtrl[0]``): ``docsClean/07`` "Complete DevInit hardware
 * initialization sequence" (``19ab858``), quickboot (``docsClean/11``) and the
 * global post-training epilogue.
 *
 * Implemented:
 *
 * - phase 0: ``0x20090``, the ``MsgMisc[0]`` branch, the PHY version decode
 *   (``0xc00ee``), the signature canary, the delay multiplier;
 * - phase 1: PHY block enable on the reference clock, MemResetL pre-reset state;
 * - phase 2: delay shift from ``0xc0080``, commit strobe;
 * - phase 3: 3.1 QBPll read-back and the ``0x800004cc`` descriptors,
 *   3.2 ``0x2008b``/``0x20072``/``0x20073``, 3.3 ``0x20011`` and
 *   ``0x01<r>0a3``, 3.4 DQ block reset, 3.5 DRAM reset and PLL sequencing,
 *   3.6 per-dbyte DQ calibration (``0x01<r>0ad``, ``0x01<r>0af``),
 *   3.7 period latch and frequency buckets;
 * - phase 6: 6.1 ACSM dividers, one-shot NOP flush, block disable;
 *   6.2 MemResetL release, the one-shot MRW burst and the ZQ calibration MPC
 *   burst (or the cold CA batches of ``train/lpca.c``); 6.3 lane state,
 *   channel commit, the DQ swizzle saved and set to identity.
 *
 * ``0x2006e = 0`` and the restores of ``0x20011``, ``0x01<r>0a3``,
 * ``0x20072/73`` and ``0x90808/13`` run later in :c:func:`devinit_epilogue`,
 * after every training stage (``docsClean`` ``34dc559``).
 *
 * Delays follow the two-tier model of ``docsClean/07``: ``delay_dfi_clks(n)``
 * waits ``(n + 1) >> shift`` RTC ticks (one dummy read below 16), and
 * ``delay_ps_or_clks()`` converts picoseconds or a scaled minimum to DFI
 * clocks.
 */
/**/#include <stdint.h>
#include "common/log.h"
#include "common/msgblk.h"
#include "common/phypara.h"
#include "hal/mmio.h"
#include "hal/timer.h"
#include "train/acsm.h"
#include "train/devinit_calc.h"
#include "train/train.h"

/** CSR read as the ``delay_dfi_clks()`` dummy read. */
#define CSR_PACE	0x20024u
/** Calibration control (``+ pstate``); bits 6:5 cleared in step 3.3. */
#define CSR_CAL_CTRL	0x20011u
/** Period-counter enable; the bit-10 falling edge latches the counters. */
#define CSR_CNT_EN	0x200e3u
/** Period-counter configuration. */
#define CSR_CNT_CFG	0x200e5u
/** CA clock-period counter. */
#define CSR_TCA_CNT	0x300bfu
/** DQ clock-period counter. */
#define CSR_TDQ_CNT	0x100e0u
/** Latched CA period (``+ pstate``). */
#define CSR_TCA		0x2000au
/** Latched DQ period (``+ pstate``). */
#define CSR_TDQ		0x20017u
/** Frequency buckets (``+ pstate``). */
#define CSR_BUCKET	0x20012u
/** Frequency bucket A (``+ pstate``). */
#define CSR_BUCKET_A	0x20186u
/** Frequency bucket B (``+ pstate``), copied from ``CSR_BUCKET_SRC``. */
#define CSR_BUCKET_B	0x20187u
/** Source of bucket B. */
#define CSR_BUCKET_SRC	0x100d5u
/** Clock select, bits 1:0: 0 gated, 1 reference, 2 PHY PLL. */
#define CSR_CLKSEL	0x200a2u
/** PLL reset: 1 assert, 2 release, 0 normal. */
#define CSR_PLLRST	0x20078u
/** MemResetL: 2 held, 3 released. */
#define CSR_MEMRESETL	0x20060u
/** Clock configuration; bit 2 selects the delay shift. */
#define CSR_UCCLK	0xc0080u
/** Sticky status read in the state reports. */
#define CSR_STICKY	0xc0086u

/** ACSM run (``docsClean/07`` "ACSM command sequencer"). */
#define CSR_ACSM_RUN	0x20020u
/** ACSM done: 1 = done or idle, 0 = running. */
#define CSR_ACSM_DONE	0x20021u
/** First instruction (``+ pstate``). */
#define CSR_ACSM_START	0x20022u
/** Last instruction (``+ pstate``). */
#define CSR_ACSM_STOP	0x20023u
/** Burst repeat count. */
#define CSR_ACSM_MODE	0x20027u
/** ACSM burst mode (``+ pstate``). */
#define CSR_ACSM_BURST	0x20041u
/**
 * Group ``0x01`` CSR of block ``r`` (the ``0x01<r>`` nibble, a dbyte),
 * offset ``xx``.
 *
 * Args:
 *     r: Block (dbyte) ``0..3``, or ``0xf`` for the broadcast alias.
 *     xx: Offset.
 */
#define RANK_CSR(r, xx)		(0x10000u | ((uint32_t)(r) << 12) | (xx))
/**
 * Group ``0x01`` CSR of block ``r``, lane ``l``, offset ``xx``.
 *
 * Args:
 *     r: Block (dbyte).
 *     l: Lane.
 *     xx: Offset.
 */
#define LANE_CSR(r, l, xx)	(RANK_CSR(r, xx) | ((uint32_t)(l) << 8))
/**
 * Write-only broadcast alias of a group ``0x01`` offset (all blocks).
 *
 * Args:
 *     xx: Offset.
 */
#define BCAST_CSR(xx)		RANK_CSR(0xf, xx)

/** Maximum number of physical dbytes. */
#define MAX_DBYTES	4
/** Low half of the signature canary written in phase 0. */
#define PHY_SIG_LO	0x6745u
/** High half of the signature canary. */
#define PHY_SIG_HI	0x00f2u

/**
 * DevInit state: what the reference keeps at fixed DMEM addresses is kept
 * here (the comments give the reference location).
 */
struct devinit {
	/** Training context. */
	struct train_ctx *c;
	/** ``Pstate & 0x0f``. */
	uint8_t ps;
	/** Raw ``Pstate`` byte (``byte[0x80000004]``). */
	uint8_t pstate;
	/** ``DfiFreqRatio``. */
	uint8_t ratio;
	/** Delay shift (``byte[0x80000404]``). */
	uint8_t shift;
	/** Clock multiplier (``byte[0x80000b68]``). */
	uint8_t mult;
	/** Multiplier enable (``byte[0x80000a80]``). */
	uint8_t mult_en;
	/** Two physical dbytes per populated K3 channel. */
	uint8_t ndbytes;
	/** PHY IP version code (``byte[0x80000403]``). */
	uint8_t ver;
	/** Non-zero to initialize the DRAM: ``Quickboot == 0`` and ``MsgMisc[7] == 0``. */
	int dram_init;
	/** ``0x01<r>0a3`` saved in step 3.3 (DMEM ``0x80000430 + 2r`` in the reference). */
	uint16_t a3[MAX_DBYTES];
	/** ``0x20011`` saved in step 3.3 (DMEM ``0x8000042a``). */
	uint16_t cal_ctrl;
	/** ``0x20037`` saved across an ACSM SRAM write. */
	uint16_t acsm_s37;
	/** ``0x20041 + ps`` saved across an ACSM SRAM write. */
	uint16_t acsm_s41;
	/** ``0x2002a`` saved across an ACSM SRAM write. */
	uint16_t acsm_s2a;
	/** RTC time at the start, for the state reports. */
	uint64_t t0;
};

/**
 * Message-block offset of ``MR<ma>_A0`` (``A1`` is the next byte).
 *
 * Args:
 *     ma: Mode-register number.
 *
 * Returns:
 *     The offset, 0 if the MR is not in the burst.
 */
static uint32_t mr_offset(unsigned int ma)
{
	switch (ma) {
	case 1: return MB_MR1_A0;
	case 2: return MB_MR2_A0;
	case 3: return MB_MR3_A0;
	case 10: return MB_MR10_A0;
	case 11: return MB_MR11_A0;
	case 12: return MB_MR12_A0;
	case 14: return MB_MR14_A0;
	case 15: return MB_MR15_A0;
	case 16: return MB_MR16_A0;
	case 17: return MB_MR17_A0;
	case 18: return MB_MR18_A0;
	case 19: return MB_MR19_A0;
	case 20: return MB_MR20_A0;
	case 22: return MB_MR22_A0;
	case 24: return MB_MR24_A0;
	case 37: return MB_MR37_A0;
	case 40: return MB_MR40_A0;
	case 41: return MB_MR41_A0;
	default: return 0;
	}
}

/**
 * ``delay_dfi_clks(n)``: wait ``(n + 1) >> shift`` RTC ticks (one dummy CSR
 * read below 16).
 *
 * Args:
 *     d: DevInit state.
 *     n: DFI clocks.
 */
static void delay_dfi_clks(const struct devinit *d, uint32_t n)
{
	uint32_t ticks = delay_scaled(n, d->shift);

	if (ticks < 16) {
		(void)csr_rd(CSR_PACE);
		return;
	}
	timer_delay_ticks(ticks);
}

/**
 * ``delay_ps_or_clks(ps, min_clks)`` (:c:func:`ps_or_clks`); the multiplier
 * is off when ``MsgMisc[3]`` is set.
 *
 * Args:
 *     d: DevInit state.
 *     ps: Time in picoseconds.
 *     min_clks: Minimum in DFI clocks.
 */
static void delay_ps_or_clks(const struct devinit *d, uint32_t ps, uint32_t min_clks)
{
	int en = d->mult_en && !(MB_GET(MsgMisc) & 0x08);

	delay_dfi_clks(d, ps_or_clks(ps, min_clks, d->c->freq, d->ratio, d->mult, en));
}

/** Commit triad: ``0x20028 = 1``, ``0x2f0a5 = 1``, ``0x2f077 = 0``. */
static void commit_strobe(void)
{
	csr_wr(0x20028, 1);
	csr_wr(0x2f0a5, 1);
	csr_wr(0x2f077, 0);
}

/**
 * Microseconds since the start of DevInit.
 *
 * Args:
 *     d: DevInit state.
 *
 * Returns:
 *     The time.
 */
static uint32_t elapsed_us(const struct devinit *d)
{
	return (uint32_t)(timer_now() - d->t0) / RTC_TICKS_PER_US;
}

/**
 * Stream the key DevInit registers (``LOG_ID_DEVINIT_STATE2``).
 *
 * Args:
 *     d: DevInit state.
 *     tag: Step tag (e.g. ``0x33`` after step 3.3).
 */
static void report_state(const struct devinit *d, uint32_t tag)
{
	log_words(0, LOG_ID_DEVINIT_STATE2, 12, tag, elapsed_us(d),
		  csr_rd(CSR_STICKY), csr_rd(CSR_CAL_CTRL), csr_rd(CSR_MEMRESETL),
		  csr_rd(CSR_TCA + d->ps), csr_rd(CSR_TDQ + d->ps),
		  csr_rd(CSR_BUCKET + d->ps), csr_rd(CSR_BUCKET_A + d->ps),
		  csr_rd(CSR_BUCKET_B + d->ps), csr_rd(CSR_BUCKET_SRC),
		  csr_rd(RANK_CSR(0, 0x0a3)));
}

/**
 * Diagnostic period latch (the result is unused); restores
 * ``0x200e3``/``0x200e5``.
 *
 * Args:
 *     d: DevInit state.
 *     tag: Log tag.
 */
static void latch_probe(const struct devinit *d, uint32_t tag)
{
	uint16_t e3 = csr_rd(CSR_CNT_EN), e5 = csr_rd(CSR_CNT_CFG);
	uint16_t pa = csr_rd(CSR_TCA_CNT), pd = csr_rd(CSR_TDQ_CNT), a, b;

	csr_wr(CSR_CNT_CFG, e5 & 0xffe0);
	csr_wr(CSR_CNT_EN, e3 | 0x0800);
	csr_wr(CSR_CNT_EN, e3 | 0x0c00);
	delay_dfi_clks(d, 10);
	csr_wr(CSR_CNT_EN, e3 | 0x0800);
	a = csr_rd(CSR_TCA_CNT);
	b = csr_rd(CSR_TDQ_CNT);
	csr_wr(CSR_CNT_EN, e3);
	csr_wr(CSR_CNT_CFG, e5);
	log_words(0, LOG_ID_DEVINIT_LATCH, 8, tag, csr_rd(CSR_CLKSEL), e3, e5, pa, pd, a, b);
}

/**
 * PHY IP version code from ``0xc00ee & 0xfff`` (``docsClean/07`` phase 0).
 *
 * Args:
 *     v: Value of ``0xc00ee``.
 *
 * Returns:
 *     ``2..6`` for ``0x101..0x105``, 7 for ``0x110``, 8 for ``0x200``,
 *     9 for ``0x240``, else 10.
 */
static uint8_t phy_version(uint16_t v)
{
	v &= 0x0fff;
	if (v >= 0x0101 && v <= 0x0105)
		return (uint8_t)(v - 0x0101 + 2);
	if (v == 0x0110)
		return 7;
	if (v == 0x0200)
		return 8;
	if (v == 0x0240)
		return 9;
	return 10;
}

/**
 * Phase 0: top-level PMU startup (``0x20090``, the ``MsgMisc[0]`` branch,
 * version, signature canary, multiplier). The reference aborts with ``0xff``
 * on a canary mismatch; here it is only logged.
 *
 * Args:
 *     d: DevInit state.
 *
 * Returns:
 *     0.
 */
static int devinit_phase0(struct devinit *d)
{
	uint16_t m_lo = rd16(0x80000424), m_hi = rd16(0x80000426);
	uint16_t ee = csr_rd(0xc00ee);
	uint32_t lo_idx;
	int branch = MB_GET(MsgMisc) & 0x01;	/* MsgMisc[0] */
	uint16_t r_lo, r_hi;

	csr_wr(0x20090, 1);
	if (branch) {
		csr_wr(0x3f01a, 0);
		csr_wr(BCAST_CSR(0x01a), 0);
		csr_wr(0x2001a, 0);
		csr_wr(0x200aa, 0);
		csr_wr(0x2001a, 3);
	}
	commit_strobe();
	if (branch) {
		csr_wr(0x2f052, 1);
		delay_dfi_clks(d, 10);
		csr_wr(0x2f052, 0);
	}
	d->ver = phy_version(ee);
	lo_idx = d->ver ? 0x9002eu : 0x90029u;
	csr_wr(lo_idx, PHY_SIG_LO);
	csr_wr(lo_idx + 1, PHY_SIG_HI);
	r_lo = csr_rd(lo_idx);
	r_hi = csr_rd(lo_idx + 1);

	d->mult_en = 1;
	d->mult = clk_mult(d->c->freq, d->ratio);
	log_words(0, LOG_ID_DEVINIT_PHASE0B, 11, d->ver, m_lo, m_hi, ee, branch, 0, 0,
		  r_lo, r_hi, d->mult, lo_idx);
	/* the reference aborts with 0xff on a mismatch; we log and continue */
	return 0;
}
/**
 * Phase 1: PHY block enable on the reference clock; MemResetL held when the
 * DRAM is initialized.
 *
 * Args:
 *     d: DevInit state.
 */
static void devinit_phase1(struct devinit *d)
{
	csr_wr(CSR_CLKSEL, (uint16_t)((csr_rd(CSR_CLKSEL) & 0xfffc) | 0x0001));
	delay_dfi_clks(d, 4);
	delay_dfi_clks(d, 0x1f);
	csr_wr(0x200f8, 1);
	if (d->dram_init)
		csr_wr(CSR_MEMRESETL, 2);
}

/**
 * Phase 2: delay shift from ``0xc0080`` and the commit strobe.
 *
 * Args:
 *     d: DevInit state.
 */
static void devinit_phase2(struct devinit *d)
{
	d->shift = delay_shift(csr_rd(CSR_UCCLK));
	commit_strobe();
}

/**
 * Step 3.1: apply the three 6-byte ``[u32 csr_idx, u16 val]`` descriptors at
 * ``0x800004cc``. A descriptor that does not name the documented CSR is
 * replaced by the documented default (and logged).
 */
static void apply_descriptors(void)
{
	static const uint32_t expect[3] = { 0x2006e, 0x70060, 0x70011 };
	static const uint16_t expect_val[3] = { 0x0001, 0x0000, 0x0000 };
	unsigned int i, k;

	for (i = 0; i < 3; i++) {
		uint32_t a = 0x800004ccu + 6 * i, idx = 0;
		uint16_t v;

		for (k = 0; k < 4; k++)
			idx |= (uint32_t)rd8(a + k) << (8 * k);
		v = (uint16_t)(rd8(a + 4) | (rd8(a + 5) << 8));
		/* apply what the host pre-loaded only if it names the documented CSR */
		if (idx != expect[i]) {
			log_words(0, LOG_ID_DEVINIT_DESC, 4, i, idx, v, 1);
			idx = expect[i];
			v = expect_val[i];
		} else {
			log_words(0, LOG_ID_DEVINIT_DESC, 4, i, idx, v, 0);
		}
		csr_wr(idx, v);
	}
}

/**
 * Step 3.4: DQ block reset on ``0x20303``-``0x20320``.
 *
 * Args:
 *     d: DevInit state.
 */
static void dq_block_reset(struct devinit *d)
{
	uint16_t u303 = csr_rd(0x20303);

	csr_wr(0x20310, 1);
	csr_wr(0x20303, (uint16_t)((u303 & 0x00ef) | 0x0010));
	csr_wr(0x20310, 0);
	csr_wr(0x2030d, 1);
	csr_wr(0x2030d, 0);
	csr_wr(0x20311, 1);
	delay_ps_or_clks(d, 130000000u, 0);
	csr_wr(0x20311, 0);
	csr_wr(0x20320, 0);
	csr_wr(0x20320, 1);
	csr_wr(0x20320, 0);
	csr_wr(0x20303, (uint16_t)(u303 & 0x00ff));
}

/**
 * Steps 13 and 14 of the normal branch of step 3.5 (shared with the PLL
 * bypass branch): PLL out of reset, switch to the PHY PLL clock.
 *
 * Args:
 *     d: DevInit state.
 */
static void pll_tail(struct devinit *d)
{
	csr_wr(CSR_PLLRST, 0);
	csr_wr(CSR_CLKSEL, 0);
	csr_wr(0x20200, 0);
	delay_ps_or_clks(d, 0, 0x20);
	csr_wr(0x200f8, 0);
	csr_wr(CSR_CLKSEL, 2);
}

/**
 * Step 3.5: DRAM reset and PHY PLL/reset sequencing, normal or bypass
 * (``PllBypassEn``), with the PLL lock wait (400 µs at 6400/4).
 *
 * Args:
 *     d: DevInit state.
 */
static void dram_reset_pll(struct devinit *d)
{
	uint16_t u0f = csr_rd(RANK_CSR(0, 0x00f) + d->ps);

	csr_wr(BCAST_CSR(0x00f) + d->ps, (uint16_t)((u0f & 0xff78) | 0x0006));
	csr_wr(0x20061, 1);
	if (!MB_GET(PllBypassEn)) {
		delay_dfi_clks(d, 4);
		csr_wr(0x20049, 0x01f0);
		csr_wr(0x20061, 0);
		csr_wr(0x200e1, 0);
		csr_wr(0x20310, 0);
		csr_wr(0x200e0, 0);
		csr_wr(0x200c3, 0);
		csr_wr(0x200e2, 3);
		delay_ps_or_clks(d, 1000000u, 0);
		csr_wr(0x200e2, 2);
		delay_ps_or_clks(d, 500000u, 0);
		csr_wr(0x200e2, 0);
		delay_ps_or_clks(d, 10000000u, 0);
		csr_wr(CSR_PLLRST, 1);
		csr_wr(0x20200, 0x0033);
		csr_wr(CSR_CLKSEL, 0);
		delay_dfi_clks(d, 6);
		csr_wr(CSR_PLLRST, 2);
		csr_wr(CSR_CLKSEL, 2);
		delay_ps_or_clks(d, 0, 10000);	/* PLL lock: 400 us at 6400/4 */
		latch_probe(d, 0x56);		/* experiment 008: PLL clock selected */
	} else {
		delay_dfi_clks(d, 4);
		csr_wr(0x20061, 0);
		csr_wr(0x200e1, 1);
		csr_wr(0x200e0, 1);
		csr_wr(0x20310, 0);
		csr_wr(0x200c3, 0);
		delay_ps_or_clks(d, 10000000u, 0);
		csr_wr(CSR_PLLRST, 1);
		csr_wr(0x20200, 0x0033);
		csr_wr(CSR_CLKSEL, 0);
		delay_ps_or_clks(d, 0, 0x20);
		csr_wr(CSR_PLLRST, 2);
		csr_wr(CSR_CLKSEL, 2);
		delay_ps_or_clks(d, 0, 1024);
	}
	pll_tail(d);
}

/**
 * Pulse bit 0 of ``0x01<r>0ac``.
 *
 * Args:
 *     r: Block.
 */
static void pulse_0ac(unsigned int r)
{
	uint16_t v = csr_rd(RANK_CSR(r, 0x0ac));

	csr_wr(RANK_CSR(r, 0x0ac), v | 1);
	csr_wr(RANK_CSR(r, 0x0ac), (uint16_t)(v & ~1u));
}

/**
 * Gate pulse around a calibration latch: set the gate bit, pulse
 * ``0x01<r>00f`` to ``(old & ~3) | 1``, wait, clear the gate and restore
 * ``old & ~1``, so ``0x01<d>00f`` stays ``0x1006`` (``docsClean`` ``34dc559``).
 *
 * Args:
 *     d: DevInit state.
 *     r: Block, or ``0xf`` for broadcast (read back from block 0).
 *     gate: Gate CSR offset.
 *     gbit: Gate bit.
 */
static void dq_gate_latch(struct devinit *d, unsigned int r, uint32_t gate, uint16_t gbit)
{
	unsigned int rr = r == 0xf ? 0 : r;

	uint16_t old_0f = csr_rd(RANK_CSR(rr, 0x00f) + d->ps);

	/*
	 * docsClean 34dc559: the pulse writes (old & ~3) | 1 and then restores
	 * old & ~1, so 0x01<d>00f stays 0x1006 through DevInit and the stages
	 * (a read-modify-write of the live value would leave 0x1004).
	 */
	csr_wr(RANK_CSR(r, gate), (uint16_t)(csr_rd(RANK_CSR(rr, gate)) | gbit));
	csr_wr(RANK_CSR(r, 0x00f) + d->ps, (uint16_t)((old_0f & ~3u) | 1u));
	delay_dfi_clks(d, ((uint32_t)(csr_rd(RANK_CSR(rr, 0x014) + d->ps) << 1) & 0x01feu) * 160u + 160u);
	csr_wr(RANK_CSR(r, gate), (uint16_t)(csr_rd(RANK_CSR(rr, gate)) & ~gbit));
	csr_wr(RANK_CSR(r, 0x00f) + d->ps, (uint16_t)(old_0f & ~1u));
}

/**
 * Step 3.6: per-block DQ calibration (``docsClean/07`` ``8aa6257``): one
 * capture per block (sub-block 0, no lane loop), the step choice in
 * ``0x01<r>0ad`` and ``0x01<r>0d6`` copied to ``0x01<r>0af``. Skipped below
 * 1600 MT/s.
 *
 * Args:
 *     d: DevInit state.
 */
static void dq_rank_cal(struct devinit *d)
{
	uint16_t dd[5], d5, gbit;
	uint32_t gate;
	unsigned int r, k, sel;

	if (d->c->freq < 1600)
		return;
	if (d->ver >= 4) {
		gate = 0x057u + d->ps;
		gbit = 1;
	} else {
		gate = d->ver >= 2 ? 0x056u : (0x014u + d->ps);
		gbit = 2;
	}

	csr_wr(BCAST_CSR(0x0d9), 0x1000);
	csr_wr(BCAST_CSR(0x00f) + d->ps,
	       (uint16_t)((csr_rd(RANK_CSR(0, 0x00f) + d->ps) & 0xfff8) | 0x0006));
	csr_wr(BCAST_CSR(gate), (uint16_t)(csr_rd(RANK_CSR(0, gate)) & ~gbit));
	csr_wr(BCAST_CSR(0x0ac), (uint16_t)(csr_rd(RANK_CSR(0, 0x0ac)) & ~1u));
	csr_wr(BCAST_CSR(0x00f) + d->ps, (uint16_t)(csr_rd(RANK_CSR(0, 0x00f) + d->ps) | 0x0005));
	delay_dfi_clks(d, 0x3000);
	csr_wr(BCAST_CSR(0x00f) + d->ps,
	       (uint16_t)((csr_rd(RANK_CSR(0, 0x00f) + d->ps) & ~0x0005u) | 0x0004));

	for (r = 0; r < d->ndbytes; r++) {
		for (k = 0; k < 5; k++)
			dd[k] = csr_rd(RANK_CSR(r, 0x0d0 + k));
		pulse_0ac(r);
		d5 = csr_rd(RANK_CSR(r, 0x0d5));
		sel = dq_step_select(dd, d5);
		csr_wr(RANK_CSR(r, 0x0ad), (uint16_t)sel);
		dq_gate_latch(d, r, gate, gbit);
		pulse_0ac(r);
		csr_wr(RANK_CSR(r, 0x0af), csr_rd(RANK_CSR(r, 0x0d6)));
		log_words(0, LOG_ID_DEVINIT_DQCAL3, 7, r, d5,
			  ((uint32_t)dd[0] << 16) | dd[1], ((uint32_t)dd[2] << 16) | dd[3], dd[4],
			  csr_rd(RANK_CSR(r, 0x0ad)), csr_rd(RANK_CSR(r, 0x0af)));
	}
	dq_gate_latch(d, 0xf, gate, gbit);
}

/**
 * Step 3.7: master clock-period calibration (latch the CA and DQ period
 * counters) and the frequency buckets.
 *
 * Args:
 *     d: DevInit state.
 *     tca: Receives the raw CA period count.
 *
 * Returns:
 *     ``TRAIN_FAIL`` when ``DfiFreqRatio`` is 0, else ``TRAIN_OK``.
 */
static enum train_status clock_period(struct devinit *d, uint16_t *tca)
{
	struct freq_buckets b;
	uint16_t old_e3 = csr_rd(CSR_CNT_EN), old_e5 = csr_rd(CSR_CNT_CFG);
	uint16_t pre_ca = csr_rd(CSR_TCA_CNT), pre_dq = csr_rd(CSR_TDQ_CNT);
	uint16_t hi_e3, ca, dq, src;
	unsigned int r;

	csr_wr(CSR_CNT_CFG, old_e5 & 0xffe0);
	csr_wr(CSR_CNT_EN, old_e3 | 0x0800);
	csr_wr(CSR_CNT_EN, old_e3 | 0x0c00);
	delay_dfi_clks(d, 10);
	hi_e3 = csr_rd(CSR_CNT_EN);
	csr_wr(CSR_CNT_EN, old_e3 | 0x0800);	/* bit 10 falling edge latches */
	ca = csr_rd(CSR_TCA_CNT);
	dq = csr_rd(CSR_TDQ_CNT);
	csr_wr(CSR_TCA + d->ps, ca & 0x01ff);
	csr_wr(CSR_TDQ + d->ps, dq & 0x01ff);
	csr_wr(CSR_CNT_EN, old_e3);
	csr_wr(CSR_CNT_CFG, old_e5);
	*tca = ca;

	src = csr_rd(CSR_BUCKET_SRC);
	if (freq_buckets(d->c->freq, d->ratio, &b)) {
		log_words(0, LOG_ID_DEVINIT_CAL2, 8, old_e3, old_e5, pre_ca, pre_dq,
			  hi_e3, ca, dq, src);
		return TRAIN_FAIL;
	}
	csr_wr(CSR_BUCKET + d->ps, b.r20012);
	csr_wr(CSR_BUCKET_A + d->ps, b.r20186);
	csr_wr(CSR_BUCKET_B + d->ps, src);
	for (r = 0; r < d->ndbytes; r++)
		csr_wr(RANK_CSR(r, 0x0d9), 0x009c);

	log_words(0, LOG_ID_DEVINIT_CAL2, 12, old_e3, old_e5, pre_ca, pre_dq, hi_e3,
		  ca, dq, src, b.f_lo, b.f_hi, b.r20012, b.r20186);
	return TRAIN_OK;
}

/**
 * Phase 3: steps 3.1 to 3.7.
 *
 * Args:
 *     d: DevInit state.
 *     tca: Receives the raw CA period count.
 *
 * Returns:
 *     The result of :c:func:`clock_period`.
 */
static enum train_status devinit_phase3(struct devinit *d, uint16_t *tca)
{
	static const uint32_t qbpll_src[7] = {
		0x20088, 0x20089, 0x2008a, 0x2008c, 0x2004a, 0x2004b, 0x2004c,
	};
	unsigned int i;

	/* 3.1 */
	if (d->pstate & 0x20)
		for (i = 0; i < 7; i++)
			mb_wr16(MB_QBPllUPllProg0 + 2 * i, csr_rd(qbpll_src[i]));
	apply_descriptors();
	/* 3.2 */
	csr_wr(0x2008b, (d->pstate & 0x80) ? 0 : (d->pstate & 1));
	csr_wr(0x20072, d->c->cs_a);
	csr_wr(0x20073, d->c->cs_b);
	/* 3.3 */
	if (!MB_GET(Quickboot)) {
		d->cal_ctrl = csr_rd(CSR_CAL_CTRL + d->ps);
		csr_wr(CSR_CAL_CTRL + d->ps, d->cal_ctrl & 0xff9f);
		for (i = 0; i < d->ndbytes; i++)
			d->a3[i] = csr_rd(RANK_CSR(i, 0x0a3));
		for (i = 0; i < d->ndbytes; i++)
			csr_wr(RANK_CSR(i, 0x0a3), csr_rd(RANK_CSR(i, 0x0a3)) & 0x000c);
	}
	report_state(d, 0x33);
	/* 3.4 */
	dq_block_reset(d);
	report_state(d, 0x34);
	/* 3.5 */
	dram_reset_pll(d);
	report_state(d, 0x35);
	latch_probe(d, 0x35);
	/* 3.6 */
	dq_rank_cal(d);
	latch_probe(d, 0x36);
	/* 3.7 */
	return clock_period(d, tca);
}

/**
 * One-shot ACSM run over instructions ``0 .. (cur >> 2) - 1``, after
 * restoring the routing saved by :c:func:`acsm_reset_ptr` (experiment 020).
 *
 * Args:
 *     d: DevInit state.
 *     cur: Cursor in halfwords (end of the program).
 *     tag: Log tag.
 *
 * Returns:
 *     0 when done, -1 on timeout.
 */
static int acsm_oneshot(const struct devinit *d, uint16_t cur, uint32_t tag)
{
	uint16_t first, done;
	uint32_t n = 0;

	/* Re-arm ACSM execution mux before triggering (Experiment 020). */
	csr_wr(0x20037u, (uint16_t)(d->acsm_s37 & ~(1u << 6)));
	csr_wr(0x2002au, d->acsm_s2a);
	csr_wr(CSR_ACSM_BURST + d->ps, d->acsm_s41);

	csr_wr(CSR_ACSM_MODE, 0);
	delay_dfi_clks(d, 6);
	csr_wr(CSR_ACSM_STOP + d->ps, (uint16_t)((cur >> 2) - 1));
	csr_wr(CSR_ACSM_RUN, 1);
	first = csr_rd(CSR_ACSM_DONE);
	done = first;
	while (!done && n < ACSM_POLL_MAX) {
		done = csr_rd(CSR_ACSM_DONE);
		n++;
	}
	csr_wr(CSR_ACSM_RUN, 0);
	log_words(0, LOG_ID_DEVINIT_ACSM, 5, tag, n, done, first, cur);
	return done ? 0 : -1;
}

/**
 * Open the ACSM SRAM for PMU writes (experiment 020: ``0x20041 = 0``,
 * ``0x2002a = 0``, ``0x20037[6] = 1``, saving the old values) and reset the
 * cursor and the start/stop instructions.
 *
 * Args:
 *     d: DevInit state.
 *     cur: Receives the cursor (0).
 */
static void acsm_reset_ptr(struct devinit *d, uint16_t *cur)
{
	/* Unlock ACSM SRAM for PMU writes (Experiment 020). */
	d->acsm_s37 = csr_rd(0x20037u);
	d->acsm_s41 = csr_rd(CSR_ACSM_BURST + d->ps);
	d->acsm_s2a = csr_rd(0x2002au);
	csr_wr(CSR_ACSM_BURST + d->ps, 0);
	csr_wr(0x2002au, 0);
	csr_wr(0x20037u, (uint16_t)(d->acsm_s37 | (1u << 6)));
	csr_wr(CSR_ACSM_START + d->ps, 0);
	csr_wr(CSR_ACSM_STOP + d->ps, 0);
	*cur = 0;
}

/**
 * Write one 4-halfword ACSM instruction at the cursor.
 *
 * Args:
 *     cur: Cursor in halfwords; advanced by 4.
 *     h0: Halfword 0.
 *     h1: Halfword 1.
 *     h2: Halfword 2.
 *     h3: Halfword 3.
 */
static void acsm_put(uint16_t *cur, uint16_t h0, uint16_t h1, uint16_t h2, uint16_t h3)
{
	uint32_t a = ACSM_SRAM_ARC + 2u * *cur;

	wr16(a, h0);
	wr16(a + 2, h1);
	wr16(a + 4, h2);
	wr16(a + 6, h3);
	*cur = (uint16_t)(*cur + 4);
}

/**
 * NOP pair with repeat count ``r`` (``r + 1`` units), split in pairs of 255
 * (``docsClean/07`` ``8aa6257``).
 *
 * Args:
 *     cur: Cursor in halfwords.
 *     r: Repeat count.
 */
static void acsm_nop(uint16_t *cur, unsigned int r)
{
	while (r > 255) {
		acsm_put(cur, 0, 0, 0, acsm_nop_hw3(255));
		acsm_put(cur, 0, 0, 0, acsm_nop_hw7(255));
		r -= 255;
	}
	acsm_put(cur, 0, 0, 0, acsm_nop_hw3(r));
	acsm_put(cur, 0, 0, 0, acsm_nop_hw7(r));
}

/**
 * One MRW (MRW-1, MRW-2) followed by the fixed inter-MRW NOP pair.
 *
 * Args:
 *     cur: Cursor in halfwords.
 *     cs: Chip-select mask.
 *     ma: Mode-register address.
 *     op: Mode-register value.
 */
static void acsm_mrw(uint16_t *cur, unsigned int cs, unsigned int ma, unsigned int op)
{
	acsm_put(cur, acsm_mrw1(cs, ma), 0, 0, 0);
	acsm_put(cur, acsm_mrw2(cs, op), 0, 0, 0);
	acsm_nop(cur, acsm_nop_count(17, 8));	/* fixed inter-MRW spacing (0x2b00) */
}

/**
 * Channel-commit pulse: ``0x2f0a0 = 1``, wait 32 DFI clocks, ``0``.
 *
 * Args:
 *     d: DevInit state.
 */
static void channel_commit(const struct devinit *d)
{
	csr_wr(0x2f0a0, 1);
	delay_dfi_clks(d, 0x20);
	csr_wr(0x2f0a0, 0);
}

/**
 * Step 6.1: ACSM dividers (``0x90808``/``0x90813``), one-shot NOP flush, PHY
 * block disable and switch to the PLL clock.
 *
 * Args:
 *     d: DevInit state.
 *
 * Returns:
 *     0, or -1 when the flush does not complete.
 */
static int devinit_phase6_1(struct devinit *d)
{
	uint16_t cur;
	int rc;

	if (d->ver >= 8) {
		csr_wr(0x90808, (uint16_t)((csr_rd(0x20314) << 8) | 1));
		csr_wr(0x90813, (uint16_t)((csr_rd(0x20315) << 8) | 1));
		csr_wr(0x9080b, csr_rd(0x9080b) & 0xff9f);
		csr_wr(0x9080c, csr_rd(0x9080c) & 0xff9f);
	}
	acsm_reset_ptr(d, &cur);
	acsm_nop(&cur, acsm_nop_count(4, 1));	/* 4-unit NOP flush */
	rc = acsm_oneshot(d, cur, 0x61);

	delay_dfi_clks(d, 0x1f);
	delay_dfi_clks(d, 4);
	csr_wr(0x200f8, 0);
	csr_wr(CSR_CLKSEL, (uint16_t)((csr_rd(CSR_CLKSEL) & 0xfffc) | 0x0002));
	csr_wr(0x2002a, 1);
	report_state(d, 0x61);
	return rc;
}

/**
 * Send the 18 initialization MRs for DevInit or quickboot.
 * When rank masks or per-rank shadows differ, send a separate burst
 * to each channel. Otherwise one burst serves both channels.
 *
 * Args:
 *     d: DevInit state.
 *     mr16: -1 for DevInit. For quickboot, send this value first and
 *         again at the regular MR16 position.
 *     tag: Log tag for each ACSM launch.
 *
 * Returns:
 *     0 on success, -1 if a one-shot times out.
 */
static int mr_table(struct devinit *d, int mr16, uint32_t tag)
{
	static const uint8_t order[] = { 19, 18, 1, 2, 3, 10, 11, 17, 12, 14, 15, 16,
					 20, 22, 24, 37, 40, 41 };
	const struct train_ctx *c = d->c;
	int split = c->cs_b && c->cs_b != c->cs_a;

	for (unsigned int i = 0; i < sizeof(order) && c->cs_b && !split; i++) {
		unsigned int ma = order[i], off = mr_offset(ma);

		if (ma != 17 && ma != 12 && ma != 14 && ma != 15 && ma != 24)
			continue;
		for (unsigned int r = 0; r < 2; r++)
			if ((c->cs_a & (1u << r)) && mb_rd8(off + r) != mb_rd8(off + 2 + r))
				split = 1;
	}

	for (unsigned int ch = 0; ch < (split ? 2u : 1u); ch++) {
		struct acsm_route saved;
		unsigned int cs = ch ? c->cs_b : c->cs_a;
		uint16_t cur;
		int rc;

		if (split)
			acsm_select_channel(&saved, ch, cs, d->shift);
		acsm_reset_ptr(d, &cur);
		acsm_nop(&cur, 0);
		if (mr16 >= 0)
			acsm_mrw(&cur, 3, 16, mr16);
		for (unsigned int i = 0; i < sizeof(order); i++) {
			unsigned int ma = order[i], off = mr_offset(ma);

			if (ma == 16 && mr16 >= 0)
				acsm_mrw(&cur, 3, ma, mr16);
			else if (ma == 17 || ma == 12 || ma == 14 || ma == 15 || ma == 24) {
				for (unsigned int r = 0; r < 2; r++)
					if (cs & (1u << r))
						acsm_mrw(&cur, 1u << r, ma, mb_rd8(off + 2 * ch + r));
			} else {
				acsm_mrw(&cur, 3, ma, mb_rd8(off));
			}
		}
		rc = acsm_oneshot(d, cur, tag);
		if (split)
			acsm_restore_channels(&saved, d->shift);
		if (rc)
			return rc;
	}
	return 0;
}

/**
 * Step 6.2: MemResetL release (``tINIT3``, ``tINIT4/5``), then either the
 * cold CA batches (``cold_ca_batches()`` of ``train/lpca.c``) or the LPDDR5
 * MRW burst of the 18 message-block MRs and the ZQ calibration MPC burst.
 *
 * Args:
 *     d: DevInit state.
 *
 * Returns:
 *     0, or -1 when a one-shot does not complete.
 */
static int devinit_phase6_2(struct devinit *d)
{
	int fast = MB_GET(MsgMisc) & 0x02;	/* MsgMisc[1]: fast tINIT */
	uint16_t cur;
	int rc, zq;

	if (!d->dram_init)
		return 0;
	csr_wr(CSR_ACSM_BURST + d->ps, 0);
	csr_wr(0x2002a, 1);
	delay_ps_or_clks(d, fast ? 2000000u : 200000000u, 0);		/* tINIT3 */
	csr_wr(CSR_MEMRESETL, 3);
	delay_ps_or_clks(d, fast ? 2000000u : 2000000000u, 0);		/* tINIT4/5 */
	if (MB_GET(Misc) & 0x01)
		csr_wr(CSR_MEMRESETL, 1);

	csr_wr(0x3f084, 0);
	csr_wr(BCAST_CSR(0x00a), 0);
	csr_wr(0x2002a, 1);
	if (cold_ca_enabled(d->c)) {
		rc = cold_ca_batches(d->c, d->ps, d->shift, 0);
		report_state(d, 0x62);
		return rc;
	}
	csr_wr(CSR_ACSM_BURST + d->ps, 1);
	rc = mr_table(d, -1, 0x62);
	if (rc)
		return rc;

	/* ZQ calibration MPC burst (step 6.2.5) */
	acsm_reset_ptr(d, &cur);
	if (!(MB_GET(MsgMisc) & 0x08)) {
		/* variant 1 (byte[0x80000a80] == 1 is fixed in phase 2) */
		acsm_nop(&cur, acsm_nop_count(5, 1));
		acsm_put(&cur, acsm_mpc25_hw0(0x0f, 0x86), 0, 0, acsm_cs_hw3(0x0f));
		acsm_put(&cur, acsm_mpc26_hw0(0, 0x86), 0, 0, acsm_cs_hw3(0));
		acsm_nop(&cur, acsm_nop_count(16, 1));
		acsm_nop(&cur, acsm_nop_count(16, 1));
		acsm_nop(&cur, acsm_nop_count(1, 1));
		acsm_nop(&cur, acsm_nop_count(10, 1));
		zq = acsm_oneshot(d, cur, 0x65);
	} else {
		/* variant 0: single MPC (cmd 0x19) */
		acsm_put(&cur, (uint16_t)((3u << 14) | (0x06u << 7) | 0x40u | 0x30u), 0, 0, acsm_cs_hw3(3));
		acsm_put(&cur, 0, 0, 0, 0);
		zq = acsm_oneshot(d, cur, 0x65);
		delay_ps_or_clks(d, 30000, 0x1e);
	}
	if (zq)
		rc = zq;
	csr_wr(CSR_ACSM_BURST + d->ps, 0);
	csr_wr(BCAST_CSR(0x00a), 0);
	channel_commit(d);
	report_state(d, 0x62);
	return rc;
}

/** State the post-training epilogue restores, saved at the end of DevInit. */
static struct {
	uint8_t pending, ps, ndbytes, cs_a, cs_b, ver;
	uint16_t cal_ctrl, r20009;
	uint16_t a3[MAX_DBYTES];
	uint16_t swz[4][8];	/* DQ bit swizzle 0x01<d>080..087 */
} epi;

/**
 * Step 6.3: channel and rank masks, ``0x20042``/``0x20044``, channel commit;
 * outside quickboot, save the DQ swizzle and set it to identity and save
 * what :c:func:`devinit_epilogue` restores.
 *
 * Args:
 *     d: DevInit state.
 */
static void devinit_phase6_3(struct devinit *d)
{
	unsigned int r;

	csr_wr(0x2007a, (uint16_t)((d->c->cs_a ? 1 : 0) | (d->c->cs_b ? 2 : 0)));
	csr_wr(0x2007e, (uint16_t)((d->c->cs_b << 2) | d->c->cs_a));
	csr_wr(0x20042, (uint16_t)(d->mult | 0x0100));
	csr_wr(0x20044, d->ratio == 2 ? 3 : 2);
	channel_commit(d);
	/*
	 * docsClean 34dc559: 0x2006e = 0 and the Quickboot == 0 restores
	 * (0x20011, 0x01<r>0a3, 0x20072/73, 0x90808/13) run in the global
	 * post-training epilogue, after every enabled stage: 0x20011 stays
	 * 0x000f during the stages. Save what the epilogue needs.
	 */
	if (!MB_GET(Quickboot)) {
		unsigned int db, i;

		/*
		 * docsClean c2f4224: save the DQ bit swizzle and program the
		 * identity 0..7 for the training stages; the epilogue restores
		 * it. (0x01<d>00c/00d are not written by DevInit: they come
		 * from the WCK2DQI oscillator in WrDq.)
		 */
		for (db = 0; db < 4; db++)
			for (i = 0; i < 8; i++) {
				epi.swz[db][i] = csr_rd(RANK_CSR(db, 0x080 + i));
				csr_wr(RANK_CSR(db, 0x080 + i), (uint16_t)i);
			}
		for (db = 0; db < d->ndbytes; db++)
			log_words(0, LOG_ID_ASSERT, 10, 0x4a6u, db, epi.swz[db][0], epi.swz[db][1],
				  epi.swz[db][2], epi.swz[db][3], epi.swz[db][4], epi.swz[db][5],
				  epi.swz[db][6], epi.swz[db][7]);
		epi.pending = 1;
		epi.ps = d->ps;
		epi.cal_ctrl = d->cal_ctrl;
		epi.ndbytes = d->ndbytes;
		for (r = 0; r < d->ndbytes; r++)
			epi.a3[r] = d->a3[r];
		epi.cs_a = d->c->cs_a;
		epi.cs_b = d->c->cs_b;
		epi.ver = d->ver;
	}
	/* 0x000a4 = 1 belongs to the WCK2DQI/WCK2DQO oscillator, not DevInit (c2f4224) */
	report_state(d, 0x63);
}

/**
 * Global post-training epilogue (``docsClean/07`` step 6.3 as of
 * ``e56f1e7``), run once after all stages: ``0x2006e = 0``, the
 * ``Quickboot == 0`` restores (``0x20072/73``, ``0x20011``, ``0x01<r>0a3``,
 * ``0x90808/13``), the compare block off, the DQ swizzle and ``0x02f009``.
 * Does nothing when DevInit did not run (or ran in quickboot).
 *
 * Not done yet: item 1, the per-rank re-emission of the final MRs and the
 * ``CAS(WS_OFF)``/``PDE``/``DES`` flush.
 */
void devinit_epilogue(void)
{
	unsigned int r, db, i;

	if (!epi.pending)
		return;
	epi.pending = 0;
	/* item 1 */
	csr_wr(0x2006e, 0);
	/* item 2 (Quickboot == 0) */
	csr_wr(0x20072, epi.cs_a);
	csr_wr(0x20073, epi.cs_b);
	csr_wr(CSR_CAL_CTRL + epi.ps, epi.cal_ctrl);
	for (r = 0; r < epi.ndbytes; r++)
		csr_wr(RANK_CSR(r, 0x0a3), epi.a3[r]);
	if (epi.ver >= 8) {
		csr_wr(0x90808, (uint16_t)((csr_rd(0x20314) << 8) | 1));
		csr_wr(0x90813, (uint16_t)((csr_rd(0x20315) << 8) | 1));
	}
	/* item 3: compare block off; the channel masks are already final */
	csr_wr(BCAST_CSR(0x0b3), 0);
	csr_wr(BCAST_CSR(0x0b4), 0);
	/* item 4: DQ bit swizzle */
	for (db = 0; db < 4; db++)
		for (i = 0; i < 8; i++)
			csr_wr(RANK_CSR(db, 0x080 + i), epi.swz[db][i]);
	csr_wr(0x2f009 + epi.ps, epi.r20009);
}

/*
 * Quickboot (Quickboot != 0): docsClean/11 "quickboot PMU internal execution
 * sequence" (066c550), hardware part only.
 */

/**
 * Quickboot MRWs: both frequency set points (``MR16 | 0x41``, the FSP-OP
 * switch with ``MR16 | 0x45``, then ``(MR16 | 0x45) & 0xbc``), the ZQ
 * calibration MPC, the per-rank ``MR40``/``MR37``, ``MR28`` and the ``SRX``
 * entry (``docsClean`` ``eae6813``, ``8110257``).
 *
 * Args:
 *     d: DevInit state.
 *
 * Returns:
 *     0, or -1 when a one-shot does not complete.
 */
static int qb_mrw(struct devinit *d)
{
	unsigned int mr16 = mb_rd8(MB_MR16_A0);
	uint16_t cur;
	unsigned int r;
	int rc;

	csr_wr(0x3f084, 0);
	csr_wr(BCAST_CSR(0x00a), 0);
	csr_wr(0x2002a, 1);
	csr_wr(CSR_ACSM_BURST + d->ps, 1);

	/*
	 * Two passes with a frequency-set-point switch (docsClean eae6813):
	 * pass 0 with MR16 | 0x41 (FSP-WR = 1, VRCG) writes the set that is
	 * not operating, MR16 | 0x45 switches FSP-OP, pass 1 with
	 * (MR16 | 0x45) & 0xbc writes the other set.
	 */
	rc = mr_table(d, mr16 | 0x41, 0x72);
	acsm_reset_ptr(d, &cur);
	acsm_nop(&cur, 0);
	acsm_mrw(&cur, 3, 16, mr16 | 0x45);
	acsm_nop(&cur, 255);
	if (acsm_oneshot(d, cur, 0x75))
		rc = -1;
	timer_delay_ticks(4 * RTC_TICKS_PER_US);	/* frequency-change settle */
	if (mr_table(d, (mr16 | 0x45) & 0xbc, 0x76))
		rc = -1;

	/* ZQCAL MPC (as step 6.2.5, variant 1) */
	acsm_reset_ptr(d, &cur);
	acsm_nop(&cur, acsm_nop_count(5, 1));
	acsm_put(&cur, acsm_mpc25_hw0(0x0f, 0x86), 0, 0, acsm_cs_hw3(0x0f));
	acsm_put(&cur, acsm_mpc26_hw0(0, 0x86), 0, 0, acsm_cs_hw3(0));
	acsm_nop(&cur, acsm_nop_count(16, 1));
	acsm_nop(&cur, acsm_nop_count(16, 1));
	acsm_nop(&cur, acsm_nop_count(1, 1));
	acsm_nop(&cur, acsm_nop_count(10, 1));
	if (acsm_oneshot(d, cur, 0x73))
		rc = -1;

	/*
	 * Quickboot-specific per-rank MR40 = 0x40, MR37 = 0x40, then the
	 * MR28 tail and the cmd 0x28 entry (docsClean 8110257, eae6813).
	 */
	acsm_reset_ptr(d, &cur);
	acsm_nop(&cur, 0);
	for (r = 0; r < 2; r++) {
		if (!((d->c->cs_a | d->c->cs_b) & (1u << r)))
			continue;
		acsm_mrw(&cur, 1u << r, 40, 0x40);
		acsm_nop(&cur, acsm_nop_count(0x22, 8));
		acsm_mrw(&cur, 1u << r, 37, 0x40);
		acsm_nop(&cur, acsm_nop_count(0x22, 8));
	}
	if (!(mb_rd8(MB_MR28_A0) & 0x20)) {
		acsm_mrw(&cur, 3, 28, mb_rd8(MB_MR28_A0) | 2u);
		acsm_nop(&cur, acsm_nop_count(0x22, 8));
	}
	acsm_put(&cur, 0xc028, 0, 0, 0x0010);	/* cmd 0x28, cs 3 */
	acsm_put(&cur, 0, 0, 0, 0);
	acsm_nop(&cur, acsm_nop_count(0x1e, 1));
	if (acsm_oneshot(d, cur, 0x74))
		rc = -1;

	csr_wr(CSR_ACSM_BURST + d->ps, 0);
	csr_wr(BCAST_CSR(0x00a), 0);
	channel_commit(d);
	return rc;
}

/**
 * Commit pulse on ``0x2f052``, issued only with ``MsgMisc[0]`` (``docsClean/11``).
 *
 * Args:
 *     d: DevInit state.
 */
static void qb_pulse_052(const struct devinit *d)
{
	if (!(MB_GET(MsgMisc) & 0x01))
		return;
	csr_wr(0x2f052, 1);
	delay_dfi_clks(d, 10);
	csr_wr(0x2f052, 0);
}

/**
 * Stream the DLL code and related CSRs along the quickboot path (experiment
 * 015).
 *
 * Args:
 *     d: DevInit state.
 *     tag: Log tag.
 */
static void qb_dll_probe(const struct devinit *d, uint32_t tag)
{
	log_words(0, LOG_ID_QB_DLLPROBE, 6, tag, elapsed_us(d), csr_rd(0x200cf),
		  csr_rd(0x2004e + d->ps), csr_rd(0x20049), csr_rd(0x200c3));
}

/**
 * Quickboot step 6 (``docsClean/11``): hardware DLL and clock recalibration;
 * the sampled DLL code goes to ``0x2004e + ps`` and ``0x2f009`` gets its
 * saved value back.
 *
 * Args:
 *     d: DevInit state.
 *     r20009: ``0x20009`` read at the start.
 */
static void qb_dll_recal(struct devinit *d, uint16_t r20009)
{
	uint16_t u = csr_rd(0x20049) & 0x01f0;

	delay_ps_or_clks(d, 0, 0x40);		/* multiplier off: 65 ticks */
	csr_wr(0x2f310, 1);
	csr_wr(0x2f0f8, 1);
	if (!MB_GET(PllBypassEn)) {
		uint16_t code;

		csr_wr(0x2f049, u | 0x0400);
		delay_ps_or_clks(d, 1000u, 0);
		csr_wr(0x2f0e0, 1);
		delay_ps_or_clks(d, 1000000u, 0);
		/* 0x200cf is live only while 0x2f0e0 == 1 (docsClean 8110257) */
		code = csr_rd(0x200cf);
		csr_wr(0x2f0c3, 1);
		csr_wr(0x2f0e0, 0);
		csr_wr(0x2f049, u | 0x0200);
		csr_wr(0x2004e + d->ps, code & 0x001f);
	} else {
		csr_wr(0x2f0c3, 1);
	}
	qb_dll_probe(d, 0x77);
	csr_wr(d->ver ? 0x9f02du : 0x9f028u, 1);	/* level, never cleared */
	csr_wr(0x2f009 + d->ps, r20009);
	log_words(0, LOG_ID_QB_DLL, 8, r20009, csr_rd(0x20049), csr_rd(0x200cf),
		  csr_rd(0x2004e + d->ps), csr_rd(RANK_CSR(0, 0x0ad)), csr_rd(RANK_CSR(0, 0x0af)),
		  csr_rd(CSR_TCA + d->ps), csr_rd(CSR_MEMRESETL));
}

#ifdef QB_STANDALONE
/**
 * Standalone quickboot: whether a ``phypara`` CSR must not be restored (the
 * DMEM window, ``0xc0080``, the ACSM and reset controls).
 *
 * Args:
 *     idx: CSR index.
 *
 * Returns:
 *     Non-zero to skip it.
 */
static int qb_skip_csr(uint32_t idx)
{
	if ((idx & 0xf0000u) == 0xd0000u || idx == 0xc0080u)
		return 1;
	switch (idx) {
	case 0x20020u:
	case 0x20027u:
	case 0x20028u:
	case 0x2002au:
	case 0x20031u:
	case 0x20041u:
	case 0x20060u:
	case 0x20078u:
		return 1;
	default:
		return 0;
	}
}

/**
 * Standalone quickboot: restore the serialized ``phypara`` segments
 * ``seg_lo..seg_hi`` from DMEM ``0x80000400``, with a commit strobe at each
 * change of CSR group.
 *
 * Args:
 *     seg_lo: First segment.
 *     seg_hi: Last segment.
 *     skip_dll: Non-zero to keep the sampled ``0x2004e + ps``.
 *     ps: Pstate offset.
 */
static void qb_restore_segs(unsigned int seg_lo, unsigned int seg_hi,
			    int skip_dll, uint8_t ps)
{
	uint32_t pos = 0, prev_grp = 0xffffffffu;
	unsigned int s;
	uint16_t j;

	for (s = 0; s < PHYPARA_NSEG && s <= seg_hi; s++) {
		const struct phypara_seg *seg = &phypara_segs[s];
		uint32_t grp = seg->base & 0xf0000u;

		if (s >= seg_lo) {
			if (prev_grp != 0xffffffffu && grp != prev_grp)
				commit_strobe();
			prev_grp = grp;
			for (j = 0; j < seg->count; j++) {
				uint32_t idx = phypara_index(seg, j);
				uint16_t val = rd16(0x80000400u + 2u * (pos + j));

				if (qb_skip_csr(idx))
					continue;
				if (skip_dll && idx == (0x2004eu + ps))
					continue;
				csr_wr(idx, val);
			}
		}
		pos += seg->count;
	}
	if (prev_grp != 0xffffffffu)
		commit_strobe();
}
#endif

/**
 * Quickboot hardware sequence (``docsClean/11``). The host writes the saved
 * ``phypara`` before the PMU starts (Pass 1 and 2, and Pass 3 early, which
 * ``docsClean`` allows) and re-applies Pass 3 and ``0x90808/13`` after the
 * PMU halts; with ``QB_STANDALONE`` the PMU restores the passes itself. No
 * period calibration, no step 3.6, no ``0x01<r>0a3`` mask, no ``tINIT``
 * wait.
 *
 * Args:
 *     d: DevInit state.
 *
 * Returns:
 *     ``TRAIN_OK``, or ``TRAIN_PARTIAL`` when a one-shot did not complete.
 */
static enum train_status quickboot_run(struct devinit *d)
{
	static const uint32_t qbpll_csr[7] = {
		0x20088, 0x20089, 0x2008a, 0x2008c, 0x2004a, 0x2004b, 0x2004c,
	};
	uint16_t r20009;
	unsigned int i;
	int flush_ok, mrw_ok;

	/* step 1: phase 0, commit strobe and canary (as DevInit), 0x20009 */
	if (devinit_phase0(d))
		return TRAIN_FAIL;
	d->shift = delay_shift(csr_rd(CSR_UCCLK));
	r20009 = csr_rd(0x20009);

	/*
	 * Standalone quickboot Pass 1 + Pass 2 (segments 0..37, 1668 halfwords
	 * at DMEM 0x80000400) + QBPll* from message block 0x130..0x13c.
	 */
#ifdef QB_STANDALONE
	qb_restore_segs(0, 37, 0, d->ps);
	qb_pulse_052(d);
	for (i = 0; i < 7; i++)
		csr_wr(qbpll_csr[i], mb_rd16(MB_QBPllUPllProg0 + 2 * i));
#else
	/*
	 * Host-assisted quickboot (experiments 013-019): the SPL already wrote
	 * Pass 1/2/3 and QBPll before starting the PMU; DMEM 0x80000400 holds
	 * no phypara in that flow. Log QBPll and keep the CSRs.
	 */
	for (i = 0; i < 7; i++)
		log_words(0, LOG_ID_PROBE_CSR, 4, qbpll_csr[i], csr_rd(qbpll_csr[i]),
			  0x58000u + ((MB_QBPllUPllProg0 + 2 * i) >> 1),
			  mb_rd16(MB_QBPllUPllProg0 + 2 * i));
#endif
	report_state(d, 0x71);

	/* step 4: startup script, 0x2008b, 0x20072/73 (no 0x01r0a3 mask), DQ block reset */
	csr_wr(0x2006e, 1);
	csr_wr(0x70060, 0);
	csr_wr(0x70011, 0);
	csr_wr(0x2008b, (d->pstate & 0x80) ? 0 : (d->pstate & 1));
	csr_wr(0x20072, d->c->cs_a);
	csr_wr(0x20073, d->c->cs_b);
	qb_dll_probe(d, 0x70);
	devinit_phase1(d);			/* reference clock, 0x200f8 = 1 */
	dq_block_reset(d);
	qb_dll_probe(d, 0x73);

	/* step 5: DRAM reset / PLL sequencing with lock wait, clock switch */
	dram_reset_pll(d);
	qb_dll_probe(d, 0x74);
	flush_ok = !devinit_phase6_1(d);	/* ACSM flush; 0x200f8 = 0, PLL clock */

	/* no tINIT; multiplier off before MRW */
	qb_pulse_052(d);
	d->mult_en = 0;
	mrw_ok = !qb_mrw(d);

	/*
	 * Before step 6 (docsClean e00a07a): back to the direct clock, clear
	 * 0x2006e, per-rank step, refresh of 0x20072/73 and the ACSM dividers,
	 * clear 0x01f0b3/b4. Quickboot ends in direct-clock mode.
	 */
	csr_wr(CSR_CLKSEL, (uint16_t)((csr_rd(CSR_CLKSEL) & 0xfffc) | 0x0001));
	delay_dfi_clks(d, 4);
	csr_wr(0x200f8, 1);
	delay_dfi_clks(d, 0x1f);
	csr_wr(0x2006e, 0);
	for (i = 0; i < 2; i++) {
		if (!((d->c->cs_a | d->c->cs_b) & (1u << i)))
			continue;
		csr_wr(0x20072, d->c->cs_a & (1u << i));
		csr_wr(0x20073, d->c->cs_b & (1u << i));
		csr_wr(0x2007a, 0);
		csr_wr(0x2007e, 0);
	}
	csr_wr(0x20072, d->c->cs_a);
	csr_wr(0x20073, d->c->cs_b);
	if (d->ver >= 8) {
		csr_wr(0x90808, (uint16_t)((csr_rd(0x20314) << 8) | 1));
		csr_wr(0x90813, (uint16_t)((csr_rd(0x20315) << 8) | 1));
	}
	csr_wr(BCAST_CSR(0x0b3), 0);
	csr_wr(BCAST_CSR(0x0b4), 0);
	report_state(d, 0x75);

	/* step 6 */
	qb_dll_probe(d, 0x75);
	qb_dll_recal(d, r20009);
	commit_strobe();

#ifdef QB_STANDALONE
	/* Standalone quickboot Pass 3 (segments 38..68, 3502 halfwords), preserving 0x2004e */
	qb_restore_segs(38, 68, 1, d->ps);
	if (d->ver >= 8) {
		csr_wr(0x90808, (uint16_t)((csr_rd(0x20314) << 8) | 1));
		csr_wr(0x90813, (uint16_t)((csr_rd(0x20315) << 8) | 1));
	}
	commit_strobe();
	qb_pulse_052(d);
#endif
	csr_wr(0x000a4, 1);
	report_state(d, 0x76);
	/*
	 * Experiment 016: the host cannot rewrite the message block after a
	 * PMU run. With the private flag 0xa5 in byte 0, select RdDQS alone
	 * for the next start of this firmware.
	 */
	if (mb_rd8(0x000) == 0xa5) {
		mb_wr8(0x000, 0);
		mb_wr16(MB_SequenceCtrl, SEQ_RDDQS);
	}
	return flush_ok && mrw_ok ? TRAIN_OK : TRAIN_PARTIAL;
}

/**
 * Run DevInit (or quickboot when ``Quickboot != 0``).
 *
 * Args:
 *     c: Training context.
 *
 * Returns:
 *     ``TRAIN_FAIL`` with no chip select or (cold CA path) a failed ACSM
 *     run; ``TRAIN_PARTIAL`` when the period did not latch or a one-shot did
 *     not complete; else ``TRAIN_OK``.
 */
enum train_status stage_devinit(struct train_ctx *c)
{
	struct devinit d = { .c = c };
	enum train_status st;
	uint16_t tca = 0;
	int flush_ok, mrw_ok;

	d.t0 = timer_now();
	d.pstate = mb_rd8(0x004);
	d.ps = d.pstate & 0x0f;
	d.ratio = MB_GET(DfiFreqRatio);
	d.shift = 1;
	d.dram_init = !MB_GET(Quickboot) && !(MB_GET(MsgMisc) & 0x80);
	/* validate() requires channel A and permits an absent channel B. */
	d.ndbytes = c->cs_b ? 4 : 2;

	log_words(0, LOG_ID_DEVINIT_INPUT, 11, mb_rd8(0x000), MB_GET(MsgMisc), d.pstate,
		  MB_GET(PllBypassEn), c->freq, d.ratio, MB_GET(Quickboot), c->cs_a, c->cs_b,
		  csr_rd(CSR_UCCLK), d.ndbytes);
	report_state(&d, 0x00);
	if (MB_GET(Quickboot))
		return quickboot_run(&d);
	/* saved before DevInit, restored by the epilogue (docsClean e56f1e7) */
	epi.r20009 = csr_rd(0x20009 + d.ps);
	if (devinit_phase0(&d))
		return TRAIN_FAIL;
	devinit_phase1(&d);
	devinit_phase2(&d);
	report_state(&d, 0x02);
	st = devinit_phase3(&d, &tca);
	report_state(&d, 0x37);
	if (st != TRAIN_OK)
		return st;
	flush_ok = !devinit_phase6_1(&d);
	if (!flush_ok && cold_ca_enabled(c))
		return TRAIN_FAIL;
	mrw_ok = !devinit_phase6_2(&d);
	if (!mrw_ok && cold_ca_enabled(c))
		return TRAIN_FAIL;
	devinit_phase6_3(&d);
	log_words(0, LOG_ID_DEVINIT_END, 5, csr_rd(0xc0086), csr_rd(CSR_MEMRESETL),
		  csr_rd(0x20011), csr_rd(0x2000a), csr_rd(0x20187));

	/* period latched (not the seed, not saturated) and both ACSM runs done */
	if ((tca & 0x01ff) != 0x0040 && (tca & 0x01ff) != 0x01ff && flush_ok && mrw_ok)
		return TRAIN_OK;
	return TRAIN_PARTIAL;
}
