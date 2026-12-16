// SPDX-License-Identifier: GPL-2.0-or-later
/* Copyright (C) 2026 Thalles Campagnani */
/**
 * Streaming of a 2D eye contour with the reference stream IDs ``0x0076``,
 * ``0x0077`` and ``0x0078`` (``docsClean/07``, ``/08``).
 */
/**/
#include <stdint.h>
#include "common/log.h"
#include "common/msgblk.h"
#include "train/eye.h"

/**
 * Stream a 2D eye contour, when ``Train2DMisc[0]`` asks for it.
 *
 * Sends the header (``0x0076``: pstate, rank, dbyte, lane), one row per VREF
 * step (``0x0077``: left edge, right edge, row) and the pick (``0x0078``:
 * VREF seed, chosen VREF row, chosen delay).
 *
 * Args:
 *     pstate: ``Pstate`` byte.
 *     rank: Rank.
 *     dbyte: Dbyte.
 *     lane: Lane.
 *     c: The contour.
 *     vref_seed: VREF the sweep started from.
 *     pick: The chosen point.
 */
void eye_stream_contour(uint8_t pstate, uint8_t rank, uint8_t dbyte, uint8_t lane,
			const struct eye_contour *c, uint16_t vref_seed,
			const struct eye_pick *pick)
{
	unsigned int y;

	if (!(MB_GET(Train2DMisc) & 1u) || MB_GET(HdtCtrl) > HDT_DETAIL)
		return;
	log_words(HDT_DETAIL, 0x0076u, 4, pstate, rank, dbyte, lane);
	for (y = 0; y < c->nrows && y < EYE_MAX_VREF; y++)
		log_words(HDT_DETAIL, 0x0077u, 3,
			  (uint16_t)c->row[y].left, (uint16_t)c->row[y].right, y);
	log_words(HDT_DETAIL, 0x0078u, 3, vref_seed, pick->v, pick->d);
}
