/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Copyright (C) 2026 Thalles Campagnani */
/**
 * Training context and the interface of the training stages.
 *
 * Each stage is a function ``stage_<name>()`` run by ``train/main.c`` for its
 * ``SequenceCtrl`` bit, in the order of the dependency model of
 * ``docsClean/07``.
 */
/**/
#ifndef TRAIN_TRAIN_H
#define TRAIN_TRAIN_H

#include <stdint.h>

/**
 * Training context, filled from the message block once and passed to every
 * stage (``docsClean/12``: no state is inherited implicitly).
 */
struct train_ctx {
	/** ``SequenceCtrl``: the stages to run. */
	uint16_t seq;
	/** ``DRAMFreq`` in MT/s. */
	uint16_t freq;
	/** Chip-select masks of channel A and B (bit ``r`` = rank ``r`` present). */
	uint8_t cs_a, cs_b;
	/** DQ masks of channel A and B. */
	uint8_t dq_a, dq_b;
	/** Non-zero for x8 devices. */
	uint8_t x8;
	/** ``Pstate`` byte of the message block. */
	uint8_t pstate;
};

/**
 * Check one channel and rank against the message-block chip selects.
 *
 * Args:
 *     c: Training context.
 *     unit: Message-block index ``2 * channel + rank`` (A0, A1, B0, B1).
 *
 * Returns:
 *     1 if the rank is present on the channel, 0 otherwise.
 */
static inline int train_present(const struct train_ctx *c, unsigned int unit)
{
	return ((unit < 2 ? c->cs_a : c->cs_b) & (1u << (unit & 1u))) != 0;
}

/**
 * Active dbytes for one rank: each populated channel contributes its
 * two dbytes (channel A: dbytes 0-1, channel B: dbytes 2-3).
 *
 * Args:
 *     c: Training context.
 *     rank: Rank, 0 or 1.
 *
 * Returns:
 *     Bit mask of the required dbytes.
 */
static inline unsigned int train_dbytes(const struct train_ctx *c, unsigned int rank)
{
	unsigned int cs = 1u << rank;

	return ((c->cs_a & cs) ? 3u : 0u) | ((c->cs_b & cs) ? 12u : 0u);
}

/** Result of a training stage. */
enum train_status {
	/** The stage completed. */
	TRAIN_OK = 0,
	/** The stage failed; the run ends with ``0xff``. */
	TRAIN_FAIL,
	/** The stage is not implemented. */
	TRAIN_NOT_IMPLEMENTED,
	/** The implemented part succeeded, but the stage is not complete. */
	TRAIN_PARTIAL
};

int cold_ca_enabled(const struct train_ctx *c);
int cold_ca_batches(const struct train_ctx *c, uint8_t ps, uint8_t shift, int post);
enum train_status stage_devinit(struct train_ctx *c);
void devinit_epilogue(void);
enum train_status stage_wrlvl(struct train_ctx *c);
enum train_status stage_rxen(struct train_ctx *c);
void wrdq_arm(const struct train_ctx *c, uint32_t pb, uint8_t ps, uint8_t ratio);
void rddqs_arm(uint32_t pb, uint8_t ps, uint8_t ratio, uint8_t cs_a, uint8_t cs_b, int rdc);
int rddqs_measure_bases(uint32_t pb, unsigned int rank, unsigned int active, int *base);
enum train_status rddqs_pass(struct train_ctx *c, int two_d);
enum train_status stage_rddqs(struct train_ctx *c);
enum train_status wrdq_pass(struct train_ctx *c, int two_d);
enum train_status stage_wrdq(struct train_ctx *c);
enum train_status stage_mxrdlat(struct train_ctx *c);
enum train_status stage_dram_dca(struct train_ctx *c);
enum train_status stage_phy_rddca(struct train_ctx *c);
enum train_status stage_phy_wrdca(struct train_ctx *c);
enum train_status stage_dram_dfe(struct train_ctx *c);
enum train_status stage_lpca(struct train_ctx *c);
void wrdq_fallback(struct train_ctx *c);

/* see train/eye.h */
struct eye_contour;
struct eye_pick;
void eye_stream_contour(uint8_t pstate, uint8_t rank, uint8_t dbyte, uint8_t lane,
			const struct eye_contour *c, uint16_t vref_seed,
			const struct eye_pick *pick);

#endif
