/* SPDX-License-Identifier: GPL-2.0-or-later */
/**
 * RxEn helpers shared by ``train/rxen.c`` and the host unit tests: the
 * three-pass lock history and the per-rank completion check.
 */
/**/
#ifndef TRAIN_RXEN_H
#define TRAIN_RXEN_H

#include "train/train.h"

/**
 * Add one pass result to a lock history and test for three passes in a row
 * without error (question AN9: a later mismatch revokes a provisional lock).
 *
 * Args:
 *     history: Lock history, one bit per pass (1 = errors), newest in bit 0.
 *     errors: Error count of this pass.
 *
 * Returns:
 *     Non-zero when the last three passes had no error.
 */
static inline int rxen_match(uint8_t *history, uint16_t errors)
{
	*history = (uint8_t)((*history << 1) | (errors != 0));
	return (*history & 7u) == 0;
}

/**
 * Stage status from the per-rank masks of locked dbytes.
 *
 * Args:
 *     c: Training context.
 *     done: Locked-dbyte masks of rank 0 and rank 1.
 *
 * Returns:
 *     ``TRAIN_OK`` when every required dbyte locked, else ``TRAIN_PARTIAL``.
 */
static inline enum train_status rxen_status(const struct train_ctx *c, const uint8_t done[2])
{
	for (unsigned int r = 0; r < 2; r++) {
		unsigned int required = train_dbytes(c, r);

		if ((done[r] & required) != required)
			return TRAIN_PARTIAL;
	}
	return TRAIN_OK;
}

#endif
