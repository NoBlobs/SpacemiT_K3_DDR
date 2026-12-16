/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Copyright (C) 2026 Thalles Campagnani */
/**
 * PMU-side memory access.
 *
 * The DMEM shared with the host (``0x8000xxxx``) and the PHY CSRs
 * (``0x90xxxxxx``) are 16-bit interfaces: only volatile 16-bit accesses (8-bit
 * for byte fields) are allowed (``docsClean/02``, ``/12``, BR-03).
 */
/**/
#ifndef HAL_MMIO_H
#define HAL_MMIO_H

#include <stdint.h>

/**
 * Volatile 16-bit read.
 *
 * Args:
 *     addr: ARC address (even).
 *
 * Returns:
 *     The halfword.
 */
static inline uint16_t rd16(uint32_t addr)
{
	return *(volatile uint16_t *)addr;
}

/**
 * Volatile 16-bit write.
 *
 * Args:
 *     addr: ARC address (even).
 *     v: Value.
 */
static inline void wr16(uint32_t addr, uint16_t v)
{
	*(volatile uint16_t *)addr = v;
}

/**
 * Volatile 8-bit read.
 *
 * Args:
 *     addr: ARC address.
 *
 * Returns:
 *     The byte.
 */
static inline uint8_t rd8(uint32_t addr)
{
	return *(volatile uint8_t *)addr;
}

/**
 * Volatile 8-bit write.
 *
 * Args:
 *     addr: ARC address.
 *     v: Value.
 */
static inline void wr8(uint32_t addr, uint8_t v)
{
	*(volatile uint8_t *)addr = v;
}

/**
 * ARC address of a PHY CSR: ``0x90000000 | (index << 1)`` (``docsClean/02``).
 *
 * Args:
 *     idx: PHY CSR index (the host DPHY word index).
 */
#define PHY_CSR_ARC(idx)	(0x90000000u | ((uint32_t)(idx) << 1))

/**
 * Compose a CSR index from a block base, a rank (or dbyte), a lane and an
 * offset, with OR only.
 *
 * Args:
 *     base: Block base, e.g. ``0x10000`` for the dbytes.
 *     rank: Rank or dbyte nibble (bits 15:12).
 *     lane: Lane nibble (bits 11:8).
 *     off: Offset (bits 7:0).
 */
#define PHY_IDX(base, rank, lane, off) \
	((uint32_t)(base) | ((uint32_t)(rank) << 12) | ((uint32_t)(lane) << 8) | (uint32_t)(off))

/**
 * Read a PHY CSR.
 *
 * Args:
 *     idx: PHY CSR index.
 *
 * Returns:
 *     The 16-bit value.
 */
static inline uint16_t csr_rd(uint32_t idx)
{
	return rd16(PHY_CSR_ARC(idx));
}

/**
 * Write a PHY CSR.
 *
 * Args:
 *     idx: PHY CSR index.
 *     v: 16-bit value.
 */
static inline void csr_wr(uint32_t idx, uint16_t v)
{
	wr16(PHY_CSR_ARC(idx), v);
}

/**
 * ARC DMEM address of a host DPHY index in the DMEM window (``0x58000``...).
 *
 * Args:
 *     idx: Host DPHY index.
 */
#define DMEM_ARC(idx)		(0x80000000u + (((uint32_t)(idx) - 0x58000u) << 1))

#endif
