// SPDX-License-Identifier: GPL-2.0-or-later
/* Copyright (C) 2026 Thalles Campagnani */
/*
 * Full-training firmware entry: validates the message block and runs the
 * stages enabled in SequenceCtrl in dependency order (docsClean/07).
 *
 * No stage is implemented yet: every enabled stage reports "not implemented"
 * and the firmware ends with 0xff, so the host never activates a DDRC on an
 * untrained PHY.
 */
#include <stdint.h>
#include "common/log.h"
#include "common/msgblk.h"
#include "hal/mailbox.h"
#include "hal/mmio.h"
#include "hal/timer.h"
#include "train/train.h"

#define FW_ID_TRAIN	0x5452414eu	/* "TRAN" */
#define TRAIN_VERSION	0x2409u		/* written to PmuRevision */

/* Our own progress majors; the host logs unknown majors as progress. */
#define MAJOR_TRAIN_START	0x30
#define MAJOR_STAGE_BASE	0x40	/* + SequenceCtrl bit number */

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

static void compute_cdd(const struct train_ctx *c)
{
	uint32_t pb = (c->pstate & 0x80u) ? 0u : (((uint32_t)c->pstate & 1u) << 20);
	int16_t rx0 = (int16_t)csr_rd(0x10024u | pb);
	int16_t rx1 = (int16_t)csr_rd(0x10025u | pb);
	int16_t tx0 = (int16_t)csr_rd(0x10026u | pb);
	int16_t tx1 = (int16_t)csr_rd(0x10027u | pb);
	int8_t rr = (int8_t)((rx0 > rx1) ? (rx0 - rx1) : (rx1 - rx0));
	int8_t ww = (int8_t)((tx0 > tx1) ? (tx0 - tx1) : (tx1 - tx0));

	if ((c->cs_a & 3u) == 3u) {
		mb_wr8(MB_CDD_ChA_RR_1_0, (uint8_t)rr);
		mb_wr8(MB_CDD_ChA_RR_0_1, (uint8_t)rr);
		mb_wr8(MB_CDD_ChA_WW_1_0, (uint8_t)ww);
		mb_wr8(MB_CDD_ChA_WW_0_1, (uint8_t)ww);
	}
	if ((c->cs_b & 3u) == 3u) {
		rx0 = (int16_t)csr_rd(0x12024u | pb);
		rx1 = (int16_t)csr_rd(0x12025u | pb);
		tx0 = (int16_t)csr_rd(0x12026u | pb);
		tx1 = (int16_t)csr_rd(0x12027u | pb);
		rr = (int8_t)((rx0 > rx1) ? (rx0 - rx1) : (rx1 - rx0));
		ww = (int8_t)((tx0 > tx1) ? (tx0 - tx1) : (tx1 - tx0));
		mb_wr8(MB_CDD_ChB_RR_1_0, (uint8_t)rr);
		mb_wr8(MB_CDD_ChB_RR_0_1, (uint8_t)rr);
		mb_wr8(MB_CDD_ChB_WW_1_0, (uint8_t)ww);
		mb_wr8(MB_CDD_ChB_WW_0_1, (uint8_t)ww);
	}
}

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

int main(void)
{
	struct train_ctx ctx = { 0 };
	uint16_t initial_0f[4], saved_0f[4];
	uint16_t initial_a3[4], saved_a3[4];
	int have_initial = 0;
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
		if (!(ctx.seq & (1u << stages[i].bit)))
			continue;
		mbox_major(MAJOR_STAGE_BASE + stages[i].bit);
		/* Experiment 100: receiver state before each early stage. */
		if (stages[i].bit <= 3 || stages[i].bit == 12) {
			for (unsigned int d = 0; d < 4; d++) {
				uint32_t db = 0x10000u | (d << 12);

				log_words(0, LOG_ID_ASSERT, 7, 0x410u, stages[i].bit, d,
					  csr_rd(db + 0xa3), csr_rd(db + 0x0f),
					  csr_rd(db), csr_rd(db + 0x57));
			}
		}
		/* Diagnostic only: reuse the entry values of CSRs a3 and 0f during RdDQS. */
		if (stages[i].bit == 0) {
			for (unsigned int d = 0; d < 4; d++) {
				initial_0f[d] = csr_rd(0x1000fu + (d << 12));
				initial_a3[d] = csr_rd(0x100a3u + (d << 12));
			}
			have_initial = 1;
		}
		int probe = have_initial && stages[i].bit == 3 && !MB_GET(Quickboot);
		if (probe) {
			for (unsigned int d = 0; d < 4; d++) {
				uint32_t addr = 0x1000fu + (d << 12);

				saved_0f[d] = csr_rd(addr);
				csr_wr(addr, initial_0f[d]);
				addr = 0x100a3u + (d << 12);
				saved_a3[d] = csr_rd(addr);
				csr_wr(addr, initial_a3[d]);
				log_words(0, LOG_ID_ASSERT, 4, 0x411u, d,
					  csr_rd(addr), csr_rd(0x1000fu + (d << 12)));
			}
		}
		st = stages[i].run(&ctx);
		if (probe) {
			for (unsigned int d = 0; d < 4; d++) {
				uint32_t addr = 0x1000fu + (d << 12);

				csr_wr(addr, saved_0f[d]);
				if (csr_rd(addr) != saved_0f[d])
					st = TRAIN_FAIL;
				addr = 0x100a3u + (d << 12);
				csr_wr(addr, saved_a3[d]);
				if (csr_rd(addr) != saved_a3[d])
					st = TRAIN_FAIL;
			}
		}
		log_words(0, LOG_ID_STAGE, 2, stages[i].bit, st);
		if (st == TRAIN_FAIL)
			fw_fatal();
		if (st != TRAIN_OK)
			incomplete |= 1u << stages[i].bit;
	}
	/* Post-DCA single-pass RdDQS retraining unless suppressed by DisableTrainingLoop */
	if (!incomplete && (ctx.seq & SEQ_RDDQS) &&
	    (ctx.seq & (SEQ_DRAM_DCA | SEQ_PHY_RDDCA | SEQ_DRAM_DFE)) &&
	    !(MB_GET(DisableTrainingLoop) & 1u)) {
		if (stage_rddqs(&ctx) == TRAIN_FAIL)
			fw_fatal();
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
