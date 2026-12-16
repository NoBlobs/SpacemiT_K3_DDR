/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Copyright (C) 2026 Thalles Campagnani */
/**
 * Pure DevInit computations (no MMIO), shared with the native unit tests:
 * frequency buckets, the two-tier delay model and the ACSM MRW, NOP and MPC
 * encodings (``docsClean/07``, ``991bb0f``).
 */
/**/
#ifndef TRAIN_DEVINIT_CALC_H
#define TRAIN_DEVINIT_CALC_H

#include <stdint.h>

/* the result of freq_buckets() (documented there; same name as the function) */
struct freq_buckets {
	uint16_t f_lo, f_hi;
	uint16_t r20012;
	uint16_t r20186;
};

/**
 * Number of the five frequency thresholds strictly exceeded.
 *
 * Args:
 *     x: Frequency.
 *
 * Returns:
 *     ``0`` to ``5``.
 */
static inline unsigned int freq_interval(uint32_t x)
{
	static const uint16_t thr[5] = { 0x014b, 0x0213, 0x031f, 0x0707, 0x0897 };
	unsigned int n = 0;

	while (n < 5 && x > thr[n])
		n++;
	return n;
}

/**
 * Fine bucket of an interval: the interval, at most 3.
 *
 * Args:
 *     n: Interval from :c:func:`freq_interval`.
 *
 * Returns:
 *     ``min(n, 3)``.
 */
static inline unsigned int freq_fine(unsigned int n)
{
	return n > 3 ? 3 : n;
}

/**
 * Compute the frequency buckets of DevInit.
 *
 * The result, ``struct freq_buckets``, holds the low and high reference
 * frequencies ``f_lo``/``f_hi`` (saturated to 16 bits), ``r20012`` (the value
 * of ``0x20012``: ``(bucket_hi << 12) | (fine_hi << 8) | (bucket_lo << 4) |
 * fine_lo``) and ``r20186`` (``0x20186``: ``(bucket_hi << 4) | fine_hi``).
 *
 * Args:
 *     dram_freq: ``DRAMFreq`` in MT/s.
 *     ratio: ``DfiFreqRatio``.
 *     b: Receives the buckets.
 *
 * Returns:
 *     0, or -1 when ``ratio`` is 0.
 */
static inline int freq_buckets(uint16_t dram_freq, uint8_t ratio, struct freq_buckets *b)
{
	uint32_t f, f_lo, f_hi;
	unsigned int n_lo, n_hi;

	if (!ratio)
		return -1;
	f = dram_freq / ratio;
	f_lo = ratio == 2 ? 2 * f : f;
	f_hi = f * 6u;
	n_lo = freq_interval(f_lo);
	n_hi = freq_interval(f_hi);
	b->f_lo = (uint16_t)(f_lo > 0xffff ? 0xffff : f_lo);
	b->f_hi = (uint16_t)(f_hi > 0xffff ? 0xffff : f_hi);
	b->r20012 = (uint16_t)(((n_hi + 2) << 12) | (freq_fine(n_hi) << 8) |
			       ((n_lo + 2) << 4) | freq_fine(n_lo));
	b->r20186 = (uint16_t)(((n_hi + 2) << 4) | freq_fine(n_hi));
	return 0;
}

/**
 * Shift of the DFI-clock delay model: ``delay_dfi_clks(n)`` waits
 * ``(n + 1) >> shift`` RTC ticks, with ``shift = 1 & ~(0xc0080 >> 2)``.
 *
 * Args:
 *     ucclk: Value of CSR ``0xc0080``.
 *
 * Returns:
 *     0 or 1.
 */
static inline uint8_t delay_shift(uint16_t ucclk)
{
	return (uint8_t)(1u & ~((unsigned int)ucclk >> 2));
}

/**
 * RTC ticks of a delay of ``n`` DFI clocks.
 *
 * Args:
 *     n: DFI clocks.
 *     shift: From :c:func:`delay_shift`.
 *
 * Returns:
 *     ``(n + 1) >> shift``.
 */
static inline uint32_t delay_scaled(uint32_t n, uint8_t shift)
{
	return (n + 1) >> shift;
}


/**
 * Clock multiplier ``byte[0x80000b68] = ceil(DRAMFreq / (DfiFreqRatio * 220))``
 * (8 at 6400 MT/s, ratio 4).
 *
 * Args:
 *     dram_freq: ``DRAMFreq`` in MT/s.
 *     ratio: ``DfiFreqRatio``.
 *
 * Returns:
 *     The multiplier, 0 when ``ratio`` is 0.
 */
static inline uint8_t clk_mult(uint16_t dram_freq, uint8_t ratio)
{
	uint32_t d = (uint32_t)ratio * 220u;

	return d ? (uint8_t)((dram_freq + d - 1) / d) : 0;
}

/**
 * DFI clocks of ``delay_ps_or_clks(ps, min_clks)``.
 *
 * ``dfi = ((ps * DRAMFreq / 2e6) + ratio + 1) / ratio``, at least
 * ``min_clks * mult * 4`` when the multiplier is enabled
 * (``byte[0x80000a80] = 1``), else at least ``min_clks + 1``. Only 32-bit
 * arithmetic: above 200,000 ps the time is converted in ns to avoid overflow.
 *
 * Args:
 *     ps: Time in picoseconds.
 *     min_clks: Minimum in DFI clocks.
 *     dram_freq: ``DRAMFreq`` in MT/s.
 *     ratio: ``DfiFreqRatio`` (0 gives ``min_clks + 1``).
 *     mult: Clock multiplier (:c:func:`clk_mult`).
 *     mult_en: Non-zero when the multiplier is enabled.
 *
 * Returns:
 *     DFI clocks to pass to ``delay_dfi_clks()``.
 */
static inline uint32_t ps_or_clks(uint32_t ps, uint32_t min_clks, uint16_t dram_freq,
				  uint8_t ratio, uint8_t mult, int mult_en)
{
	uint32_t v, dfi, c;

	if (!ratio)
		return min_clks + 1;
	if (ps <= 200000u)
		v = ps * dram_freq / 2000000u;
	else
		v = (ps / 1000u) * dram_freq / 2000u;
	dfi = (v + ratio + 1u) / ratio;
	c = (mult_en && mult) ? min_clks * mult * 4u : min_clks + 1u;
	return dfi > c ? dfi : c;
}

/**
 * ACSM halfword of an LPDDR5 MRW-1 (``hw[0]``).
 *
 * Args:
 *     cs: Chip-select mask (1 rank 0, 2 rank 1, 3 both).
 *     ma: Mode-register address.
 *
 * Returns:
 *     The halfword.
 */
static inline uint16_t acsm_mrw1(unsigned int cs, unsigned int ma)
{
	return (uint16_t)(((cs & 3u) << 14) | ((ma & 0x7fu) << 7) | 0x0058u);
}

/**
 * ACSM halfword of an LPDDR5 MRW-2 (``hw[0]``); ``OP[7]`` goes to bit 6.
 *
 * Args:
 *     cs: Chip-select mask.
 *     op: Mode-register value.
 *
 * Returns:
 *     The halfword.
 */
static inline uint16_t acsm_mrw2(unsigned int cs, unsigned int op)
{
	return (uint16_t)(((cs & 3u) << 14) | ((op & 0x7fu) << 7) | ((op & 0x80u) >> 1) | 0x0008u);
}

/**
 * Repeat count of an ACSM NOP pair: ``ceil(cycles / div) - 1``.
 *
 * Args:
 *     cycles: Cycles to wait.
 *     div: Divisor (1 raw, 8 inter-MRW).
 *
 * Returns:
 *     The repeat count ``r``.
 */
static inline unsigned int acsm_nop_count(unsigned int cycles, unsigned int div)
{
	return (cycles + div - 1u) / div - 1u;
}

/**
 * ``S3`` of a timed NOP: ``((r & 7) << 12) | 0x0b00``, 0 when ``r`` is 0.
 *
 * Args:
 *     r: Repeat count.
 *
 * Returns:
 *     The halfword.
 */
static inline uint16_t acsm_nop_hw3(unsigned int r)
{
	return r ? (uint16_t)(((r & 7u) << 12) | 0x0b00u) : 0;
}

/**
 * ``S7`` of a timed NOP: the upper bits ``r[7:3]`` in bits 14:10.
 *
 * Args:
 *     r: Repeat count.
 *
 * Returns:
 *     The halfword.
 */
static inline uint16_t acsm_nop_hw7(unsigned int r)
{
	return (uint16_t)((r & 0xf8u) << 7);
}

/**
 * ``S0`` of the first half (command ``0x25``) of the variant-1 ZQ MPC.
 *
 * Args:
 *     cs: Chip-select mask.
 *     op: MPC operand.
 *
 * Returns:
 *     The halfword.
 */
static inline uint16_t acsm_mpc25_hw0(unsigned int cs, unsigned int op)
{
	unsigned int f = ((op >> 1) & 0x40u) | 0x30u;

	return (uint16_t)(((cs & 3u) << 14) | (f << 7) | f);
}

/**
 * ``S3`` chip-select flag: ``0x0010`` when rank 1 is selected.
 *
 * Args:
 *     cs: Chip-select mask.
 *
 * Returns:
 *     The halfword.
 */
static inline uint16_t acsm_cs_hw3(unsigned int cs)
{
	return (cs & 2u) ? 0x0010u : 0;
}

/**
 * ``S0`` of the second half (command ``0x26``) of the variant-1 ZQ MPC.
 *
 * Args:
 *     cs: Chip-select mask.
 *     op: MPC operand.
 *
 * Returns:
 *     The halfword.
 */
static inline uint16_t acsm_mpc26_hw0(unsigned int cs, unsigned int op)
{
	return (uint16_t)(((cs & 3u) << 14) | ((op & 0x7fu) << 7) | (op & 0x7fu));
}

/**
 * DevInit step 3.6 step selection: the first ``k`` in ``0..4`` with
 * ``2 * d[k] >= d5`` and ``|d[k+1] - d[k] - d5| <= d5 * 14 / 100``, where
 * ``d[5] = 0x3ff``.
 *
 * Args:
 *     d: The five measured delays.
 *     d5: The reference delay.
 *
 * Returns:
 *     The selected ``k``, or 5 when none fits.
 */
static inline unsigned int dq_step_select(const uint16_t d[5], uint16_t d5)
{
	unsigned int k, tol = d5 * 14u / 100u;

	for (k = 0; k < 5; k++) {
		int next = k < 4 ? d[k + 1] : 0x3ff;
		int diff = next - (int)d[k] - (int)d5;

		if (diff < 0)
			diff = -diff;
		if (2u * d[k] >= d5 && (unsigned int)diff <= tol)
			return k;
	}
	return 5;
}

#endif
