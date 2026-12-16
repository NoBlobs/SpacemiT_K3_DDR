/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Copyright (C) 2026 Thalles Campagnani */
/**
 * ARCv2 auxiliary registers of the PMU core, read and written only with the
 * ``lr``/``sr`` instructions (``docsClean/12``).
 */
/**/
#ifndef ARCH_AUX_H
#define ARCH_AUX_H

#include <stdint.h>

/** ``IDENTITY``: core architecture version and core number. */
#define AUX_IDENTITY	0x004
/** ``STATUS32``: processor status (flags, halt bit). */
#define AUX_STATUS32	0x00a
/** ``AUX_RTC_CTRL``: real-time counter control (enable, atomicity). */
#define AUX_RTC_CTRL	0x103
/** ``AUX_RTC_LOW``: low word of the 64-bit real-time counter. */
#define AUX_RTC_LOW	0x104
/** ``AUX_RTC_HIGH``: high word of the 64-bit real-time counter. */
#define AUX_RTC_HIGH	0x105
/** ``ERET``: exception return address. */
#define AUX_ERET	0x400
/** ``ECR``: exception cause register. */
#define AUX_ECR		0x403
/** ``EFA``: exception fault address. */
#define AUX_EFA		0x404

/** ``BCR_VER``: first build configuration register (public ARCv2 ISA). */
#define AUX_BCR_VER	0x060
/** First index of the first block of build configuration registers. */
#define AUX_BCR_FIRST	0x060
/** Last index of the first block of build configuration registers. */
#define AUX_BCR_LAST	0x07f
/** First index of the second block of build configuration registers. */
#define AUX_BCR2_FIRST	0x0c0
/** Last index of the second block of build configuration registers. */
#define AUX_BCR2_LAST	0x0ff

/**
 * Read an auxiliary register (``lr``).
 *
 * Args:
 *     reg: Auxiliary register number, a compile-time constant.
 *
 * Returns:
 *     The 32-bit register value.
 */
#define aux_read(reg)		__builtin_arc_lr(reg)
/**
 * Write an auxiliary register (``sr``).
 *
 * Args:
 *     reg: Auxiliary register number, a compile-time constant.
 *     val: Value, converted to 32 bits.
 */
#define aux_write(reg, val)	__builtin_arc_sr((uint32_t)(val), reg)

#endif
