// SPDX-License-Identifier: GPL-2.0-or-later
/* Copyright (C) 2026 Thalles Campagnani */
/**
 * Streaming log filtered by the message block.
 *
 * Nothing is streamed when ``MsgMisc`` has ``MSGMISC_NO_STREAM``; otherwise a
 * message of level ``L`` is streamed only when ``L < HdtCtrl``.
 */
/**/
#include <stdarg.h>
#include "common/log.h"
#include "common/msgblk.h"
#include "hal/mailbox.h"

/** Most words one :c:func:`log_words` call streams. */
#define LOG_MAX_ARGS	31

/**
 * Whether a message of a level is streamed.
 *
 * Args:
 *     level: Message level (0 is the most important).
 *
 * Returns:
 *     Non-zero when streaming is on and ``level < HdtCtrl``.
 */
int log_enabled(uint8_t level)
{
	if (MB_GET(MsgMisc) & MSGMISC_NO_STREAM)
		return 0;
	return level < MB_GET(HdtCtrl);
}

/**
 * Stream a buffer of words, if the level is enabled.
 *
 * Args:
 *     level: Message level.
 *     id: Stream ID (``LOG_ID_*``).
 *     p: Words to stream.
 *     len: Number of words.
 */
void log_stream(uint8_t level, uint16_t id, const uint32_t *p, uint16_t len)
{
	if (log_enabled(level))
		mbox_stream(id, p, len);
}

/**
 * Stream a list of 32-bit arguments, if the level is enabled.
 *
 * Args:
 *     level: Message level.
 *     id: Stream ID (``LOG_ID_*``).
 *     n: Number of variadic arguments, at most ``LOG_MAX_ARGS``.
 *     ...: The words, each passed as ``uint32_t``.
 */
void log_words(uint8_t level, uint16_t id, int n, ...)
{
	uint32_t buf[LOG_MAX_ARGS];
	va_list ap;
	int i;

	if (!log_enabled(level))
		return;
	if (n > LOG_MAX_ARGS)
		n = LOG_MAX_ARGS;
	va_start(ap, n);
	for (i = 0; i < n; i++)
		buf[i] = va_arg(ap, uint32_t);
	va_end(ap);
	mbox_stream(id, buf, (uint16_t)n);
}
