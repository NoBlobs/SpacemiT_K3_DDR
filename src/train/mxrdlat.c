// SPDX-License-Identifier: GPL-2.0-or-later
/* Copyright (C) 2026 Thalles Campagnani */
/**
 * MxRdLat (``SequenceCtrl[9]``): maximum read latency calibration
 * (``docsClean/07``).
 *
 * The 11-slot DES/CAS/WFF/RFF sequence is not specified in full. A
 * Pattern 0 eye sweep cannot establish a latency. Leave both the master
 * and per-dbyte latency registers unchanged until measurement is available.
 */
/**/
#include "train/train.h"

/**
 * Reserve the stage for maximum read latency calibration.
 * Leave the PHY and message-block results untouched.
 *
 * Args:
 *     c: Training context (unused).
 *
 * Returns:
 *     ``TRAIN_NOT_IMPLEMENTED`` until the measurement is available.
 */
enum train_status stage_mxrdlat(struct train_ctx *c)
{
	(void)c;
	return TRAIN_NOT_IMPLEMENTED;
}
