// SPDX-License-Identifier: GPL-2.0-or-later
/* Copyright (C) 2026 Thalles Campagnani */
/**
 * Training firmware entry: validates the message block and runs the stages
 * enabled in ``SequenceCtrl`` in dependency order (``docsClean/07``), then the
 * global post-training epilogue.
 *
 * A stage that returns anything but ``TRAIN_OK`` is recorded and the run goes
 * on, so experiments see the effect of the implemented parts; the run then
 * ends with ``0xff``, so the host never activates a DDRC on an incompletely
 * trained PHY. ``TRAIN_FAIL`` ends the run at once.
 */
/**/
#include <stdint.h>
#include "common/log.h"
#include "common/msgblk.h"
#include "hal/mailbox.h"
#include "hal/mmio.h"
#include "hal/timer.h"
#include "train/train.h"

/** Firmware id ``"TRAN"``. */
#define FW_ID_TRAIN	0x5452414eu
/** Firmware version, written to ``PmuRevision``. */
#define TRAIN_VERSION	0x2409u

/** Major progress code: training started (the host logs unknown majors as progress). */
#define MAJOR_TRAIN_START	0x30
/** Major progress code of a stage: this base plus its ``SequenceCtrl`` bit. */
#define MAJOR_STAGE_BASE	0x40

/** The stages, in dependency order, with their ``SequenceCtrl`` bit. */
static const struct {
	uint16_t bit;
	enum train_status (*run)(struct train_ctx *);
} stages[] = {
	{ 0, stage_devinit },
	{ 12, stage_lpca },
	{ 1, stage_wrlvl },
	{ 2, stage_rxen },
	{ 3, stage_rddqs },
	{ 6, stage_dram_dca },
	{ 7, stage_phy_rddca },
	{ 10, stage_dram_dfe },
	{ 4, stage_wrdq },
	{ 8, stage_phy_wrdca },
	{ 9, stage_mxrdlat },
};

/**
 * Estimate the largest absolute rank-to-rank delay difference across
 * both dbytes of one channel. K3 mode 0 has one linear receive gate per
 * dbyte and one transmit delay per data lane.
 *
 * Args:
 *     pb: Pstate bank offset.
 *     ch: Channel index (0 for A, 1 for B).
 *     reg: Rank 0 delay offset (``0x20`` for RxEn, ``0x26`` for WrDq).
 *     lanes: Number of lanes per dbyte (1 for RxEn, 8 for WrDq).
 *
 * Returns:
 *     Maximum absolute difference in delay steps, saturated to 255.
 */
static uint8_t cdd_delta(uint32_t pb, unsigned int ch, unsigned int reg, unsigned int lanes)
{
	unsigned int max = 0;

	for (unsigned int d = 2 * ch; d < 2 * ch + 2; d++)
		for (unsigned int l = 0; l < lanes; l++) {
			uint32_t addr = pb | 0x10000u | (d << 12) | (l << 8) | reg;
			unsigned int a = csr_rd(addr), b = csr_rd(addr + 1u);
			unsigned int diff = a > b ? a - b : b - a;

			if (diff > max)
				max = diff;
		}
	return max > 255 ? 255 : max;
}

/**
 * Write the same CDD estimate for both directions of each dual-rank
 * channel, separately for read/read and write/write.
 *
 * Args:
 *     c: Training context.
 */
static void compute_cdd(const struct train_ctx *c)
{
	uint32_t pb = (c->pstate & 0x80u) ? 0u : (((uint32_t)c->pstate & 1u) << 20);

	for (unsigned int ch = 0; ch < 2; ch++) {
		uint8_t rr, ww;

		if ((ch ? c->cs_b : c->cs_a) != 3)
			continue;
		rr = cdd_delta(pb, ch, 0x20, 1);
		ww = cdd_delta(pb, ch, 0x26, 8);
		mb_wr8(ch ? MB_CDD_ChB_RR_1_0 : MB_CDD_ChA_RR_1_0, rr);
		mb_wr8(ch ? MB_CDD_ChB_RR_0_1 : MB_CDD_ChA_RR_0_1, rr);
		mb_wr8(ch ? MB_CDD_ChB_WW_1_0 : MB_CDD_ChA_WW_1_0, ww);
		mb_wr8(ch ? MB_CDD_ChB_WW_0_1 : MB_CDD_ChA_WW_0_1, ww);
	}
}

/**
 * Fill the training context from the message block and check it.
 *
 * Args:
 *     c: Receives the context.
 *
 * Returns:
 *     0 when valid; 1 no DevInit (outside quickboot) or reserved
 *     ``SequenceCtrl`` bits, 2 unsupported ``DRAMFreq``, 3 bad
 *     ``CsPresentChA``, 4 bad ``CsPresentChB``, 5 bad ``X8Mode``.
 */
static int validate(struct train_ctx *c)
{
	uint16_t freq = MB_GET(DRAMFreq);
	uint8_t x8 = MB_GET(X8Mode);

	c->seq = MB_GET(SequenceCtrl);
	c->cs_a = MB_GET(CsPresentChA);
	c->cs_b = MB_GET(CsPresentChB);
	c->dq_a = MB_GET(EnabledDQsChA);
	c->dq_b = MB_GET(EnabledDQsChB);
	c->x8 = x8;
	c->freq = freq;
	c->pstate = MB_GET(Pstate);

	/* a quickboot-state run (Quickboot != 0) may enable stages without DevInit */
	if ((!(c->seq & SEQ_DEVINIT) && !MB_GET(Quickboot)) || (c->seq & SEQ_RESERVED))
		return 1;
	if (freq != 4800 && freq != 6400)
		return 2;
	if (c->cs_a != 1 && c->cs_a != 3)
		return 3;
	if (c->cs_b > 3 || c->cs_b == 2)
		return 4;
	if (x8 != 0x0 && x8 != 0xa && x8 != 0xf)
		return 5;
	return 0;
}

/**
 * Training entry: validate, run the enabled stages (``WrDq`` bit clear:
 * the WrDq fallback), the optional post-DCA RdDQS pass, the global
 * epilogue and the CDD bytes, then end with :c:func:`fw_done` or
 * :c:func:`fw_fatal`.
 */
int main(void)
{
	struct train_ctx ctx = { 0 };
	uint32_t boot[3] = { FW_ID_TRAIN, TRAIN_VERSION, 0 };
	unsigned int i;
	uint32_t incomplete = 0;
	int err;

	timer_init();
	mbox_major(MAJOR_TRAIN_START);
	log_stream(HDT_ASSERT - 1, LOG_ID_BOOT, boot, 3);
	MB_SET(PmuRevision, TRAIN_VERSION);

	err = validate(&ctx);
	if (err) {
		log_words(0, LOG_ID_ASSERT, 2, (uint32_t)__LINE__, (uint32_t)err);
		fw_fatal();
	}

	/*
	 * Every enabled stage runs in order. A stage that is not (fully)
	 * implemented is reported and the run continues, so experiments see
	 * the effect of the implemented parts; the run then ends with 0xff so
	 * the host never activates the DDRC on an incompletely trained PHY.
	 */
	for (i = 0; i < sizeof(stages) / sizeof(stages[0]); i++) {
		enum train_status st;

		if (stages[i].bit == 4 && !(ctx.seq & SEQ_WRDQ) &&
		    !MB_GET(Quickboot) && ctx.seq != SEQ_DEVINIT) {
			wrdq_fallback(&ctx);
			continue;
		}
		/* AN20: refine writes then reads after the optional 1D retries. */
		if (stages[i].bit == 9 && !incomplete && !MB_GET(Disable2D)) {
			if ((ctx.seq & SEQ_WRDQ) && wrdq_pass(&ctx, 1) != TRAIN_OK)
				fw_fatal();
			if ((ctx.seq & SEQ_RDDQS) && rddqs_pass(&ctx, 1) != TRAIN_OK)
				fw_fatal();
		}
		if (!(ctx.seq & (1u << stages[i].bit)))
			continue;
		mbox_major(MAJOR_STAGE_BASE + stages[i].bit);
		st = stages[i].run(&ctx);
		log_words(0, LOG_ID_STAGE, 2, stages[i].bit, st);
		if (st == TRAIN_FAIL)
			fw_fatal();
		if (st != TRAIN_OK)
			incomplete |= 1u << stages[i].bit;
		if (incomplete)
			continue;
		if (stages[i].bit == 6 && (ctx.seq & SEQ_RDDQS) &&
		    !(MB_GET(DisableTrainingLoop) & 1u) && stage_rddqs(&ctx) != TRAIN_OK)
			fw_fatal();
		if (stages[i].bit == 7 && (ctx.seq & SEQ_RDDQS) && (MB_GET(MR20_A0) & 3u) &&
		    !(MB_GET(DisableTrainingLoop) & 2u)) {
			if (ctx.seq & SEQ_WRDQ) {
				uint32_t pb = ctx.pstate & 0x80u ? 0 : (ctx.pstate & 1u) << 20;

				csr_wr(pb | 0x1f009u, 4);
			}
			if (stage_rddqs(&ctx) != TRAIN_OK)
				fw_fatal();
		}
		if (stages[i].bit == 8 && !(MB_GET(DisableTrainingLoop) & 4u)) {
			if (ctx.seq & SEQ_WRDQ) {
				if (stage_wrdq(&ctx) != TRAIN_OK)
					fw_fatal();
			} else if (ctx.seq != SEQ_DEVINIT) {
				wrdq_fallback(&ctx);
			}
		}
	}
	/* global post-training epilogue: restores held back since DevInit */
	devinit_epilogue();
	if (!incomplete && !MB_GET(Quickboot) && ctx.seq != SEQ_DEVINIT)
		compute_cdd(&ctx);
	if (incomplete) {
		log_words(0, LOG_ID_ASSERT, 2, (uint32_t)__LINE__, incomplete);
		fw_fatal();
	}
	fw_done();
}
