/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Copyright (C) 2026 Thalles Campagnani */
/**
 * Time base: the 64-bit ARC real-time counter (RTC) and busy-wait delays.
 */
/**/
#ifndef HAL_TIMER_H
#define HAL_TIMER_H

#include <stdint.h>

/** RTC ticks per microsecond, measured against the SPL timer: ~399.9 (``logsRefs/001``). */
#define RTC_TICKS_PER_US	400u

void timer_init(void);
uint64_t timer_now(void);
/* Busy-wait for 'ticks' RTC ticks; < 16 uses PHY bus pacing (docsClean BR-06). */
void timer_delay_ticks(uint32_t ticks);

/**
 * Busy-wait for a number of microseconds.
 *
 * Args:
 *     us: Microseconds.
 */
static inline void timer_delay_us(uint32_t us)
{
	timer_delay_ticks(us * RTC_TICKS_PER_US);
}

#endif
