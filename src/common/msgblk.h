/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Copyright (C) 2026 Thalles Campagnani */
/**
 * The LPDDR5 1D message block at ARC ``0x80000000`` (``docsClean/05``).
 *
 * It is accessed only by byte offset with 8- and 16-bit volatile accesses,
 * never as a C struct. Field offsets and sizes (``MB_<name>``,
 * ``MB_<name>_SZ``) come from the generated ``common/msgblk_fields.h``.
 */
/**/
#ifndef COMMON_MSGBLK_H
#define COMMON_MSGBLK_H

#include <stdint.h>
#include "hal/mmio.h"
#include "common/msgblk_fields.h"

/** ARC address of the message block (host PHY index ``0x58000``). */
#define MB_BASE		0x80000000u

/**
 * Read a message-block byte.
 *
 * Args:
 *     off: Byte offset in the message block.
 *
 * Returns:
 *     The byte.
 */
static inline uint8_t mb_rd8(uint32_t off)
{
	return rd8(MB_BASE + off);
}

/**
 * Write a message-block byte.
 *
 * Args:
 *     off: Byte offset in the message block.
 *     v: Value.
 */
static inline void mb_wr8(uint32_t off, uint8_t v)
{
	wr8(MB_BASE + off, v);
}

/**
 * Read a message-block halfword.
 *
 * Args:
 *     off: Byte offset in the message block (even).
 *
 * Returns:
 *     The halfword.
 */
static inline uint16_t mb_rd16(uint32_t off)
{
	return rd16(MB_BASE + off);
}

/**
 * Write a message-block halfword.
 *
 * Args:
 *     off: Byte offset in the message block (even).
 *     v: Value.
 */
static inline void mb_wr16(uint32_t off, uint16_t v)
{
	wr16(MB_BASE + off, v);
}

/**
 * Read a message-block field by name, with the access size of its definition.
 *
 * Args:
 *     name: Field name, as in ``MB_<name>`` of ``common/msgblk_fields.h``.
 *
 * Returns:
 *     The field value (8 or 16 bits).
 */
#define MB_GET(name) \
	((MB_##name##_SZ == 2) ? mb_rd16(MB_##name) : mb_rd8(MB_##name))
/**
 * Write a message-block field by name, with the access size of its definition.
 *
 * Args:
 *     name: Field name, as in ``MB_<name>``.
 *     v: Value, truncated to the field size.
 */
#define MB_SET(name, v) do { \
	if (MB_##name##_SZ == 2) \
		mb_wr16(MB_##name, (uint16_t)(v)); \
	else \
		mb_wr8(MB_##name, (uint8_t)(v)); \
} while (0)

/* SequenceCtrl stage bits (docsClean/05) */
/** ``SequenceCtrl`` bit 0: DevInit (``docsClean/05``). */
#define SEQ_DEVINIT	(1u << 0)
/** ``SequenceCtrl`` bit 1: write leveling (WCK2CK). */
#define SEQ_WRLVL	(1u << 1)
/** ``SequenceCtrl`` bit 2: receive enable (read gate). */
#define SEQ_RXEN	(1u << 2)
/** ``SequenceCtrl`` bit 3: read DQS (read delay and receiver VREF). */
#define SEQ_RDDQS	(1u << 3)
/** ``SequenceCtrl`` bit 4: write DQ (write delay and DRAM VREF). */
#define SEQ_WRDQ	(1u << 4)
/** ``SequenceCtrl`` bit 6: DRAM duty-cycle adjustment. */
#define SEQ_DRAM_DCA	(1u << 6)
/** ``SequenceCtrl`` bit 7: PHY read duty-cycle adjustment. */
#define SEQ_PHY_RDDCA	(1u << 7)
/** ``SequenceCtrl`` bit 8: PHY write duty-cycle adjustment. */
#define SEQ_PHY_WRDCA	(1u << 8)
/** ``SequenceCtrl`` bit 9: maximum read latency. */
#define SEQ_MXRDLAT	(1u << 9)
/** ``SequenceCtrl`` bit 10: DRAM decision-feedback equalization. */
#define SEQ_DRAM_DFE	(1u << 10)
/** ``SequenceCtrl`` bit 12: LPDDR5 CA training. */
#define SEQ_LPCA	(1u << 12)
/** ``SequenceCtrl`` bits with no stage (5, 11, 13-15). */
#define SEQ_RESERVED	((1u << 5) | (1u << 11) | (0x7u << 13))

/* MsgMisc bits */
/** ``MsgMisc`` bit 4: no streaming messages at all. */
#define MSGMISC_NO_STREAM	(1u << 4)

/* HdtCtrl levels: a stream message is sent when level < HdtCtrl */
/**
 * ``HdtCtrl`` level of detailed messages (a message is sent when its level is below ``HdtCtrl``).
 */
#define HDT_DETAIL	0x05
/** ``HdtCtrl`` level of coarse messages. */
#define HDT_COARSE	0x0a
/** ``HdtCtrl`` level of stage messages. */
#define HDT_STAGE	0xc8
/** ``HdtCtrl`` level of assertion messages. */
#define HDT_ASSERT	0xc9

#endif
