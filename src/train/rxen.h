/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef TRAIN_RXEN_H
#define TRAIN_RXEN_H

#include "train/train.h"

/* Each populated channel contributes two dbytes for this rank. */
static inline unsigned int rxen_required(const struct train_ctx *c, unsigned int rank)
{
	unsigned int cs = 1u << rank;

	return ((c->cs_a & cs) ? 3u : 0u) | ((c->cs_b & cs) ? 12u : 0u);
}

static inline enum train_status rxen_status(const struct train_ctx *c, const uint8_t done[2])
{
	for (unsigned int r = 0; r < 2; r++) {
		unsigned int required = rxen_required(c, r);

		if ((done[r] & required) != required)
			return TRAIN_PARTIAL;
	}
	return TRAIN_OK;
}

#endif
