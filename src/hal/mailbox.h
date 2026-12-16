/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Copyright (C) 2026 Thalles Campagnani */
/**
 * PMU to host mailbox (``docsClean/08``): major messages, 32-bit words and
 * streaming messages, and the two terminal paths.
 */
/**/
#ifndef HAL_MAILBOX_H
#define HAL_MAILBOX_H

#include <stdint.h>

/** Major message: training (or quickboot) complete. */
#define MBOX_MAJOR_DONE		0x07
/** Major message: a streaming message follows. */
#define MBOX_MAJOR_STREAM	0x08
/** Major message: fatal error, the PMU halts. */
#define MBOX_MAJOR_FATAL	0xff

void mbox_major(uint16_t code);
void mbox_word(uint32_t w);

/* Streaming: header (id << 16) | len, then len payload words. */
void mbox_stream(uint16_t id, const uint32_t *payload, uint16_t len);

/* Terminal paths: never return. */
__attribute__((noreturn)) void fw_done(void);
__attribute__((noreturn)) void fw_fatal(void);

#endif
