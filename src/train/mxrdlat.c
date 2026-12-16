// SPDX-License-Identifier: GPL-2.0-or-later
/* Copyright (C) 2026 Thalles Campagnani */
/**
 * MxRdLat (``SequenceCtrl[9]``), K3 6400 MT/s, ratio 4 (answer AN19).
 * The 11 ACSM command calls expand to 20 slots at entry zero.
 */
/**/
#include <stdint.h>
#include "common/msgblk.h"
#include "hal/mmio.h"
#include "train/acsm.h"
#include "train/train.h"

/**
 * Latch the channel masks or a new latency with a 32-clock pulse.
 *
 * Args:
 *     shift: From :c:func:`delay_shift`.
 */
static void mrl_pulse(uint8_t shift)
{
	csr_wr(0x2f0a0u, 1);
	acsm_delay_dfi_clks(32, shift);
	csr_wr(0x2f0a0u, 0);
}

/**
 * Clear the sticky comparison bits before the sweep and after each sample.
 *
 * Args:
 *     pb: Pstate bank offset.
 */
static void mrl_clear(uint32_t pb)
{
	static const uint16_t clear[] = { 0, 0x1ff, 0x3ff, 0x1ff, 0 };

	for (unsigned int i = 0; i < 5; i++)
		csr_wr(pb | 0x1f0bbu, clear[i]);
}

/**
 * Set the master latency and the corresponding dbyte latencies.
 *
 * Args:
 *     pb: Pstate bank offset.
 *     active: Dbyte mask of the current rank or of all ranks at commit.
 *     latency: DFI clocks, 0 through 31.
 */
static void mrl_write(uint32_t pb, unsigned int active, unsigned int latency)
{
	csr_wr(pb | 0x2f00du, latency);
	for (unsigned int d = 0; d < 4; d++)
		if (active & (1u << d))
			csr_wr(pb | 0x10000u | (d << 12), latency);
}

/**
 * Measure the smallest passing latency for rank 1 then rank 0. Resume
 * at the previous maximum, add the DFI margin once and saturate at 31.
 * Each populated rank must pass on all its active dbytes.
 *
 * Args:
 *     c: Training context with the channel masks, rate and Pstate.
 *
 * Returns:
 *     ``TRAIN_OK`` after commit, ``TRAIN_FAIL`` on an empty topology,
 *     ACSM error or exhausted search, ``TRAIN_NOT_IMPLEMENTED`` outside
 *     the 6400 MT/s ratio-4 profile.
 */
enum train_status stage_mxrdlat(struct train_ctx *c)
{
	uint32_t pb = (c->pstate & 0x80u) ? 0u : ((c->pstate & 1u) << 20);
	uint8_t ps = c->pstate & 0x0fu;
	unsigned int all = train_dbytes(c, 0) | train_dbytes(c, 1);
	unsigned int lat = 0;
	uint16_t rep = (MB_GET(MsgMisc) & 4u) ? 0 : 15;
	enum train_status status = TRAIN_FAIL;
	uint8_t shift;

	if (c->freq != 6400 || MB_GET(DfiFreqRatio) != 4)
		return TRAIN_NOT_IMPLEMENTED;
	if (!all)
		return TRAIN_FAIL;
	shift = delay_shift(csr_rd(0xc0080u));
	csr_wr(0x20072u, c->cs_a);
	csr_wr(0x20073u, c->cs_b);
	csr_wr(0x2007eu, 0);
	csr_wr(0x2007au, 0);
	mrl_pulse(shift);

	csr_wr(pb | 0x1ffb0u, csr_rd(pb | 0x100b0u) | 4u);
	csr_wr(0x7f060u, MB_GET(RdWrInvert) ? 0x008cu : 0x0088u);
	for (unsigned int i = 0x7f061u; i <= 0x7f064u; i++)
		csr_wr(i, 0xffffu);
	csr_wr(0x7f065u, 0);
	mrl_clear(pb);
	csr_wr(pb | 0x1f0b9u, 0xff);
	csr_wr(pb | 0x1f0bau, 1);
	csr_wr(pb | 0x1f0a7u, 0);
	csr_wr(pb | 0x1f0b3u, 0x1ff);
	csr_wr(pb | 0x1f0b4u, 0x1ff);
	csr_wr(pb | 0x1f0b1u, 1);
	csr_wr(pb | 0x1ffb5u, 0);
	for (unsigned int d = 0; d < 4; d++)
		if (all & (1u << d))
			csr_wr(pb | 0x10fb5u | (d << 12), 1);
	if (!(MB_GET(MR3_A0) & 0xc0u))
		csr_wr(pb | 0x1f8b5u, 0);
	csr_wr(0x7f0d6u, 0x0100);
	csr_wr(0x7f0d7u, 0x0100);
	csr_wr(0x20079u, 1);
	csr_wr(0x20079u, 0);
	csr_wr(0x7f011u, 0x0016);

	for (int rank = 1; rank >= 0; rank--) {
		unsigned int active = train_dbytes(c, rank);

		if (!active)
			continue;
		if (acsm_load_mrl(ps, 1u << rank))
			goto out;
		for (; lat <= 31; lat++) {
			uint16_t errors = 0;

			mrl_write(pb, active, lat);
			acsm_delay_dfi_clks(20, shift);
			mrl_pulse(shift);
			if (acsm_run_oneshot(ps, 0, ACSM_MRL_SLOTS - 1, rep, shift, 0))
				goto out;
			for (unsigned int d = 0; d < 4; d++)
				if (active & (1u << d))
					errors |= csr_rd(pb | 0x100bdu | (d << 12));
			mrl_clear(pb);
			if (!errors)
				break;
		}
		if (lat > 31)
			goto out;
	}
	lat += MB_GET(DFIMRLMargin);
	mrl_write(pb, all, lat > 31 ? 31 : lat);
	mrl_pulse(shift);
	status = TRAIN_OK;
out:
	csr_wr(pb | 0x1f0b3u, 0);
	csr_wr(pb | 0x1f0b4u, 0);
	csr_wr(pb | 0x1f0b1u, 0);
	return status;
}
