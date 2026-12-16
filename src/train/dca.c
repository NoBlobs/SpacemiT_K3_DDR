// SPDX-License-Identifier: GPL-2.0-or-later
/* Copyright (C) 2026 Thalles Campagnani */
/**
 * DRAM DCA (``SequenceCtrl[6]``), PHY RdDCA (``[7]``), PHY WrDCA (``[8]``) and
 * DRAM DFE (``[10]``) stages (``docsClean/07``).
 *
 * AN20 specifies 13 complementary duty codes per PHY dbyte and four
 * independently scored DRAM DFE gains per byte. The two DCA stages
 * break worst-lane ties by the sum of widths across lanes and edges.
 *
 * DRAM DCA applies the configured MR30. On the reference profile it
 * converges to ``MR30 = 0`` and may be omitted (``docsClean`` ``fec7e62``).
 */
/**/
#include <stdint.h>
#include "common/msgblk.h"
#include "hal/mmio.h"
#include "hal/timer.h"
#include "train/acsm.h"
#include "train/eye.h"
#include "train/devinit_calc.h"
#include "train/train.h"

/**
 * Apply the configured ``MR30`` to each populated channel and rank.
 * Publish ``TrainedDRAMDCA_*`` after its MRW succeeds. This applies
 * a preset without a duty-cycle sweep.
 *
 * Args:
 *     c: Training context.
 *
 * Returns:
 *     ``TRAIN_FAIL`` on an MRW error, otherwise ``TRAIN_OK``.
 */
enum train_status stage_dram_dca(struct train_ctx *c)
{
	static const uint16_t dca_off[4] = {
		MB_TrainedDRAMDCA_A0, MB_TrainedDRAMDCA_A1,
		MB_TrainedDRAMDCA_B0, MB_TrainedDRAMDCA_B1,
	};
	uint8_t ps = c->pstate & 0x0fu;
	uint8_t shift = delay_shift(csr_rd(0xc0080u));
	unsigned int r;
	uint32_t polls = 0;

	csr_wr(0x10072u, csr_rd(0x10072u));
	csr_wr(0x1f00au, 0);
	csr_wr(0x2002au, 1);

	for (r = 0; r < 4; r++) {
		static const uint8_t ma = 30;
		uint8_t op = mb_rd8(MB_MR30_A0 + r);

		if (!train_present(c, r))
			continue;
		if (acsm_unit_mrw(ps, shift, r, &ma, &op, 1, &polls))
			return TRAIN_FAIL;
		mb_wr8(dca_off[r], op);
	}

	csr_wr(0x2f0a0u, 1);
	(void)csr_rd(0x20024u);
	csr_wr(0x2f0a0u, 0);
	return TRAIN_OK;
}

/** AN20 candidate search type. */
enum adjust { READ_DCA, WRITE_DCA, DRAM_DFE };

/** Per-dbyte eye statistics across both edges. */
struct duty_score {
	/** Worst lane width and sum of all widths, in delay steps. */
	uint16_t worst, sum;
	/** Winning code, or gain for DRAM DFE. */
	uint8_t code;
};

/** Temporary settings for one AN20 search. */
struct duty_scan {
	/** Training context. */
	const struct train_ctx *ctx;
	/** Pstate bank offset. */
	uint32_t pb;
	/** Pstate index and DFI delay shift. */
	uint8_t ps, shift;
	/** Determines the burst and delay registers. */
	enum adjust kind;
	/** Linear start of the read window per dbyte. */
	int base[4];
};

/**
 * Write one high-speed mode register using an MRW pair and a 64-clock
 * interval (two command clocks and a repeat-NOP with r = 31).
 *
 * Args:
 *     s: Active search.
 *     cs: Rank mask on the currently enabled channels.
 *     ma: Mode-register address.
 *     op: Mode-register operand.
 *
 * Returns:
 *     Zero on completion, non-zero on SRAM mismatch or timeout.
 */
static int duty_mrw(const struct duty_scan *s, unsigned int cs, uint8_t ma, uint8_t op)
{
	uint16_t words[16];

	acsm_pack_mrw(cs, ma, op, words);
	words[3] = words[7] = acsm_cs_hw3(cs);
	acsm_pack_nop(31, words + 8);
	return acsm_load_slots(s->ps, 0, words, 4) ||
	       acsm_run_oneshot(s->ps, 0, 3, 0, s->shift, 0);
}

/**
 * Encode the two complementary nibbles without changing the upper byte.
 *
 * Args:
 *     orig: Pre-training CSR readback.
 *     code: Duty code from 0 through 12, complemented for the second CSR.
 *
 * Returns:
 *     Value to write to the selected CSR.
 */
static uint16_t duty_pair(uint16_t orig, unsigned int code)
{
	return (orig & 0xff00u) | ((12u - code) << 4) | code;
}

/**
 * Sweep a single edge in parallel across populated dbytes. Track contiguous
 * passing runs without storing the entire delay grid. A lane with no
 * captured beats cannot contribute a passing point.
 *
 * Args:
 *     s: Active search.
 *     rank: Selected rank.
 *     edge: Zero for rising, one for falling.
 *     dbi: Non-zero for a separate lane-8 pass.
 *     score: Per-dbyte minima and sums accumulated over the passes.
 *
 * Returns:
 *     Zero on completion, -1 on a failed launch.
 */
static int duty_edge(const struct duty_scan *s, unsigned int rank, unsigned int edge,
		     int dbi, struct duty_score score[4])
{
	uint8_t run[4][9] = { { 0 } }, longest[4][9] = { { 0 } };
	unsigned int active = train_dbytes(s->ctx, rank);
	unsigned int read = s->kind == READ_DCA;
	unsigned int first = dbi ? 8 : 0, end = dbi ? 9 : 8;
	unsigned int reg = rank + (dbi ? 0x28u : read ? 0x10u + 2 * edge : 0x26u);
	unsigned int count = read && !dbi ? 128 : 212;
	uint32_t pb = s->pb;

	for (unsigned int x = 0; x < count; x++) {
		for (unsigned int d = 0; d < 4; d++) {
			if (!(active & (1u << d)))
				continue;
			csr_wr(pb | 0x10f00u | (d << 12) | reg,
			       read && !dbi ? rdc_pack_delay(s->base[d] + x) : x);
		}
		if (!x) {
			csr_wr(0x2f0a0u, 1);
			acsm_delay_dfi_clks(32, s->shift);
			csr_wr(0x2f0a0u, 0);
			for (unsigned int d = 0; d < 4; d++)
				if (active & (1u << d))
					csr_wr(pb | 0x10fb5u | (d << 12), edge ? 0x1401 : 0x2801);
		}
		csr_wr(pb | 0x1f0bbu, 0x3ff);
		csr_wr(pb | 0x1f0bbu, 0);
		if (acsm_run_oneshot(s->ps, ACSM_BURST_ENTRY, read ? 217 : ACSM_P0_STOP,
				     15, s->shift, 0))
			return -1;
		for (unsigned int d = 0; d < 4; d++) {
			if (!(active & (1u << d)))
				continue;
			for (unsigned int l = first; l < end; l++) {
				uint32_t addr = pb | 0x10000u | (d << 12) | (l << 8);

				if (csr_rd(addr | 0xb7u) || !csr_rd(addr | 0xb8u))
					run[d][l] = 0;
				else if (++run[d][l] > longest[d][l])
					longest[d][l] = run[d][l];
			}
		}
	}
	for (unsigned int d = 0; d < 4; d++) {
		if (!(active & (1u << d)))
			continue;
		for (unsigned int l = first; l < end; l++) {
			unsigned int n = longest[d][l];
			unsigned int width = n && n < count ? n - 1 : 0;

			if (width < score[d].worst)
				score[d].worst = width;
			score[d].sum += width;
		}
	}
	return 0;
}

/**
 * Measure one candidate and retain the best code independently per dbyte.
 * Exact ties keep the earlier code. Only PHY DCA uses the sum tie-break.
 *
 * Args:
 *     s: Active search.
 *     rank: Selected rank.
 *     code: DCA code or DFE gain.
 *     best: Running best scores of this rank.
 *
 * Returns:
 *     Zero on completion, -1 on a failed measurement or MRW.
 */
static int duty_candidate(struct duty_scan *s, unsigned int rank, unsigned int code,
			  struct duty_score best[4])
{
	struct duty_score score[4] = { 0 };
	unsigned int active = train_dbytes(s->ctx, rank);
	int dbi = MB_GET(MR3_A0) & 0xc0u;

	for (unsigned int d = 0; d < 4; d++)
		score[d].worst = 0xffff;
	for (int extra = 0; extra <= !!dbi; extra++) {
		int rc = 0;

		if (extra) {
			csr_wr(s->pb | 0x1f001u, 1);
			rc = duty_mrw(s, 1u << rank, 46, 4);
		}
		for (unsigned int edge = 0; edge < 2 && !rc; edge++)
			rc = duty_edge(s, rank, edge, extra, score);
		if (extra) {
			rc |= duty_mrw(s, 1u << rank, 46, 0);
			csr_wr(s->pb | 0x1f001u, 0);
		}
		if (rc)
			return -1;
	}
	for (unsigned int d = 0; d < 4; d++) {
		if (!(active & (1u << d)))
			continue;
		if (score[d].worst > best[d].worst ||
		    (s->kind != DRAM_DFE && score[d].worst == best[d].worst &&
		     score[d].sum > best[d].sum)) {
			best[d] = score[d];
			best[d].code = code;
		}
	}
	return 0;
}

/**
 * Apply one MR24 value per populated unit with isolated channel routing.
 * Publish results only after every final write completes.
 *
 * Args:
 *     s: Active DFE search.
 *     values: MR24 map in A0, A1, B0, B1 order.
 *     publish: Zero when restoring the entry values after failure.
 *
 * Returns:
 *     Zero on success, -1 on a failed write.
 */
static int dfe_apply(const struct duty_scan *s, const uint8_t values[4], int publish)
{
	static const uint16_t out[] = {
		MB_TrainedDRAMDFE_A0, MB_TrainedDRAMDFE_A1,
		MB_TrainedDRAMDFE_B0, MB_TrainedDRAMDFE_B1
	};
	int failed = 0;

	for (unsigned int u = 0; u < 4; u++) {
		struct acsm_route saved;
		unsigned int cs = 1u << (u & 1u);

		if (!train_present(s->ctx, u))
			continue;
		acsm_select_channel(&saved, u >> 1, cs, s->shift);
		failed |= duty_mrw(s, cs, 24, values[u]);
		acsm_restore_channels(&saved, s->shift);
	}
	if (failed)
		return -1;
	if (publish)
		for (unsigned int u = 0; u < 4; u++) {
			if (!train_present(s->ctx, u))
				continue;
			mb_wr8(MB_MR24_A0 + u, values[u]);
			mb_wr8(out[u], values[u]);
		}
	return 0;
}

/**
 * Save or restore all per-lane settings touched by AN20. The PHY runs one
 * stage at a time. Keep the snapshot out of the PMU stack.
 *
 * Args:
 *     s: Active search.
 *     restore: Zero to capture, non-zero to restore.
 */
static void duty_snapshot(const struct duty_scan *s, int restore)
{
	static const uint8_t offsets[] = { 0x80, 0x10, 0x11, 0x12, 0x13, 0x4e, 0x4f,
					  0x26, 0x27, 0x28, 0x29 };
	static uint16_t saved[4][9][sizeof(offsets)], mode[4], enable[4];
	unsigned int active = train_dbytes(s->ctx, 0) | train_dbytes(s->ctx, 1);

	for (unsigned int d = 0; d < 4; d++) {
		uint32_t base = s->pb | 0x10000u | (d << 12);

		if (!(active & (1u << d)))
			continue;
		if (restore) {
			csr_wr(base | 9u, mode[d]);
			csr_wr(base | 7u, enable[d]);
		} else {
			mode[d] = csr_rd(base | 9u);
			enable[d] = csr_rd(base | 7u);
		}
		for (unsigned int l = 0; l < 9; l++)
			for (unsigned int i = 0; i < sizeof(offsets); i++) {
				uint32_t addr = base | (l << 8) | offsets[i];

				if (restore)
					csr_wr(addr, saved[d][l][i]);
				else
					saved[d][l][i] = csr_rd(addr);
				if (!restore && !i)
					csr_wr(addr, 0);
			}
	}
}

/**
 * Search PHY duty codes or DRAM DFE gains at 6400 MT/s (AN20).
 * Keep the initial settings until all populated ranks have valid winners.
 *
 * Args:
 *     c: Training context.
 *     kind: Read DCA, write DCA or DRAM DFE.
 *
 * Returns:
 *     TRAIN_OK on commit, TRAIN_FAIL on a measurement or commit error,
 *     TRAIN_NOT_IMPLEMENTED outside the AN20 profile.
 */
static enum train_status duty_train(struct train_ctx *c, enum adjust kind)
{
	struct duty_scan s = { .ctx = c, .kind = kind, .ps = c->pstate & 15u,
		.pb = (c->pstate & 0x80u) ? 0 : (c->pstate & 1u) << 20 };
	struct duty_score best[2][4] = { 0 };
	uint16_t orig[2][4][2];
	uint8_t old[4], gains[4] = { 0 };
	unsigned int reg = kind == READ_DCA ? 0x62 : 0x5e;
	unsigned int cs = c->cs_a | c->cs_b;
	int ok = 0;

	if (c->freq != 6400 || MB_GET(DfiFreqRatio) != 4)
		return TRAIN_NOT_IMPLEMENTED;
	if (!cs)
		return TRAIN_FAIL;
	s.shift = delay_shift(csr_rd(0xc0080u));
	duty_snapshot(&s, 0);
	for (unsigned int u = 0; u < 4; u++)
		old[u] = mb_rd8(MB_MR24_A0 + u);
	if (kind != DRAM_DFE) {
		csr_wr(s.pb | 0x1f007u, 1);
		for (unsigned int r = 0; r < 2; r++)
			for (unsigned int d = 0; d < 4; d++) {
				uint32_t addr = s.pb | 0x10000u | (d << 12) | (reg + r);

				if (!(train_dbytes(c, r) & (1u << d)))
					continue;
				orig[r][d][0] = csr_rd(addr);
				orig[r][d][1] = csr_rd(addr + 2);
			}
	}
	if (kind == READ_DCA) {
		rddqs_arm(s.pb, s.ps, 4, c->cs_a, c->cs_b, 1);
		csr_wr(s.pb | 0x1f0b9u, 1);
		csr_wr(s.pb | 0x1f0bau, 1);
	} else {
		wrdq_arm(c, s.pb, s.ps, 4);
	}
	csr_wr(s.pb | 0x1f001u, 0);
	csr_wr(0x2f0a0u, 1);
	acsm_delay_dfi_clks(32, s.shift);
	csr_wr(0x2f0a0u, 0);

	for (unsigned int g = 0; g < (kind == DRAM_DFE ? 4u : 1u); g++) {
		if (kind == DRAM_DFE && duty_mrw(&s, cs, 24, g * 0x11u))
			goto out;
		for (unsigned int r = 0; r < 2; r++) {
			unsigned int active = train_dbytes(c, r);

			if (!active)
				continue;
			if (kind == READ_DCA) {
				if (acsm_load_gen(s.ps, 0, 20, acsm_rdc_mrw_slot, 1u << r) ||
				    acsm_run_oneshot(s.ps, 0, 19, 0, s.shift, 0) ||
				    acsm_load_gen(s.ps, 200, 18, acsm_rdc_slot, 1u << r) ||
				    rddqs_measure_bases(s.pb, r, active, s.base))
					goto out;
			} else if (acsm_load_burst_p0(s.ps, 1u << r)) {
				goto out;
			}
			if (kind == DRAM_DFE) {
				if (duty_candidate(&s, r, g, best[r]))
					goto out;
				continue;
			}
			for (unsigned int code = 0; code <= 12; code++) {
				for (unsigned int d = 0; d < 4; d++) {
					uint32_t addr = s.pb | 0x10000u | (d << 12) | (reg + r);

					if (!(active & (1u << d)))
						continue;
					csr_wr(addr, duty_pair(orig[r][d][0], code));
					csr_wr(addr + 2, duty_pair(orig[r][d][1], 12 - code));
				}
				csr_wr(0x20079u, 1);
				csr_wr(0x20079u, 0);
				if (duty_candidate(&s, r, code, best[r]))
					goto out;
			}
		}
	}
	for (unsigned int r = 0; r < 2; r++)
		for (unsigned int d = 0; d < 4; d++) {
			if (!(train_dbytes(c, r) & (1u << d)))
				continue;
			if (!best[r][d].worst)
				goto out;
			gains[(d & 2u) + r] |= best[r][d].code << (4 * (d & 1u));
		}
	ok = kind != DRAM_DFE || !dfe_apply(&s, gains, 1);
out:
	if (kind == DRAM_DFE) {
		if (!ok)
			dfe_apply(&s, old, 0);
	} else {
		for (unsigned int r = 0; r < 2; r++)
			for (unsigned int d = 0; d < 4; d++) {
				uint32_t addr = s.pb | 0x10000u | (d << 12) | (reg + r);
				unsigned int code = best[r][d].code;

				if (!(train_dbytes(c, r) & (1u << d)))
					continue;
				for (unsigned int k = 0; k < 2; k++) {
					uint16_t val = orig[r][d][k];

					csr_wr(addr + 2 * k, ok ? duty_pair(val, k ? 12 - code : code) : val);
				}
			}
		csr_wr(0x20079u, 1);
		csr_wr(0x20079u, 0);
	}
	csr_wr(s.pb | 0x1ffb5u, 0);
	csr_wr(s.pb | 0x1f0b0u, 0);
	csr_wr(s.pb | 0x1f0b1u, 0);
	csr_wr(s.pb | 0x1f056u, 0);
	csr_wr(0x20079u, 0);
	csr_wr(0x7f011u, csr_rd(0x70011u) & ~0x10u);
	csr_wr(0x20041u + s.ps, 0);
	csr_wr(0x200a3u, 1);
	csr_wr(0x200a3u, 0);
	duty_snapshot(&s, 1);
	return ok ? TRAIN_OK : TRAIN_FAIL;
}

/**
 * Train both complementary PHY read duty fields for each rank and dbyte.
 *
 * Args:
 *     c: Training context.
 *
 * Returns:
 *     TRAIN_OK if RDQS is disabled, otherwise the AN20 search status.
 */
enum train_status stage_phy_rddca(struct train_ctx *c)
{
	if (!(MB_GET(MR20_A0) & 3u))
		return TRAIN_OK;
	return duty_train(c, READ_DCA);
}

/**
 * Train both complementary PHY write duty fields per rank and dbyte.
 *
 * Args:
 *     c: Training context.
 *
 * Returns:
 *     The AN20 search status. A missing eye fails the stage.
 */
enum train_status stage_phy_wrdca(struct train_ctx *c)
{
	return duty_train(c, WRITE_DCA);
}

/**
 * Select and apply the lower and upper MR24 gains per channel and rank.
 *
 * Args:
 *     c: Training context.
 *
 * Returns:
 *     The AN20 search status. A zero best width on either byte fails the stage.
 */
enum train_status stage_dram_dfe(struct train_ctx *c)
{
	return duty_train(c, DRAM_DFE);
}
