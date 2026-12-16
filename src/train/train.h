/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Copyright (C) 2026 Thalles Campagnani */
#ifndef TRAIN_TRAIN_H
#define TRAIN_TRAIN_H

#include <stdint.h>

/* Explicit training context (docsClean/12: no state inherited implicitly). */
struct train_ctx {
	uint16_t seq;
	uint16_t freq;
	uint8_t cs_a, cs_b;
	uint8_t dq_a, dq_b;
	uint8_t x8;
	uint8_t pstate;
};

/* TRAIN_PARTIAL: the implemented part succeeded, the stage is not complete. */
enum train_status { TRAIN_OK = 0, TRAIN_FAIL, TRAIN_NOT_IMPLEMENTED, TRAIN_PARTIAL };

int slow_rdc_control(const struct train_ctx *c, uint8_t ps, uint8_t shift, unsigned int rank, int ones);
int cold_ca_enabled(const struct train_ctx *c);
int cold_ca_batches(const struct train_ctx *c, uint8_t ps, uint8_t shift, int post);
enum train_status stage_devinit(struct train_ctx *c);
void devinit_epilogue(void);
enum train_status stage_wrlvl(struct train_ctx *c);
enum train_status stage_rxen(struct train_ctx *c);
enum train_status stage_rddqs(struct train_ctx *c);
enum train_status stage_wrdq(struct train_ctx *c);
enum train_status stage_mxrdlat(struct train_ctx *c);
enum train_status stage_dram_dca(struct train_ctx *c);
enum train_status stage_phy_rddca(struct train_ctx *c);
enum train_status stage_phy_wrdca(struct train_ctx *c);
enum train_status stage_dram_dfe(struct train_ctx *c);
enum train_status stage_lpca(struct train_ctx *c);
void wrdq_fallback(struct train_ctx *c);

struct eye_contour;
struct eye_pick;
void eye_stream_contour(uint8_t pstate, uint8_t rank, uint8_t dbyte, uint8_t lane,
			const struct eye_contour *c, uint16_t vref_seed,
			const struct eye_pick *pick);

#endif
