/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Copyright (C) 2026 Thalles Campagnani */
/**
 * Filtered streaming log and the stream IDs of this firmware.
 *
 * The IDs are our own (``docs/firmware/streaming-ids.rst``), in
 * ``0x0800``-``0x0fff``, outside the ``0x0000``-``0x02ff`` range of the
 * reference firmware. Several IDs belong to retired experiments and are kept
 * so old logs still decode.
 */
/**/
#ifndef COMMON_LOG_H
#define COMMON_LOG_H

#include <stdint.h>

/** Boot record: firmware id, version, build. */
#define LOG_ID_BOOT		0x0800
/** Fatal exception: ``ECR``, ``ERET``, ``EFA``, stack pointer. */
#define LOG_ID_EXCEPTION	0x0801
/** Assertion or diagnostic record: a tag or ``__LINE__``, then values. */
#define LOG_ID_ASSERT		0x0802
/** Training stage result: ``SequenceCtrl`` bit, status. */
#define LOG_ID_STAGE		0x0803
/** Probe firmware: (auxiliary register, value) pairs. */
#define LOG_ID_PROBE_BCR	0x0810
/** Probe firmware: RTC control, low and high words, ... */
#define LOG_ID_PROBE_RTC	0x0811
/** Probe firmware: (CSR index, value) pairs. */
#define LOG_ID_PROBE_CSR	0x0812
/** Probe firmware: (ARC address, halfword) pairs. */
#define LOG_ID_PROBE_DMEM	0x0813
/** Probe firmware: memory test results. */
#define LOG_ID_PROBE_MEM	0x0814
/** Probe firmware: instruction self-test results. */
#define LOG_ID_PROBE_ISA	0x0815
/** CSR dump firmware: ``phypara``/ACSM read-out summary. */
#define LOG_ID_CSRDUMP		0x0820
/** CSR scan firmware: first index, count, packed halfwords. */
#define LOG_ID_CSRSCAN		0x0821
/** PLL probe firmware: tag, time in µs, packed register values. */
#define LOG_ID_PLLPROBE		0x0822
/* 0x0830-0x0833: DevInit per docsClean b03a788 (experiment 006, retired) */
/** Retired (docsClean ``b03a788``, experiment 006): clock-period calibration values. */
#define LOG_ID_DEVINIT_CAL	0x0830
/** Retired: ``0xc0086``, ``0x100a3``, ``0x20060``. */
#define LOG_ID_DEVINIT_STATE	0x0831
/** Retired: ticks, ``0x300bf``, ``0x100e0``, ``0x100d5``. */
#define LOG_ID_DEVINIT_WATCH	0x0832
/** Retired: (ARC address, halfword) pairs. */
#define LOG_ID_DEVINIT_DMEM	0x0833
/* 0x0834-0x0837: DevInit per docsClean 0041e77 */
/** DevInit inputs: message-block fields, ``0xc0080``, rank count. */
#define LOG_ID_DEVINIT_INPUT	0x0834
/** DevInit ACSM one-shot: tag, poll iterations, final busy. */
#define LOG_ID_DEVINIT_ACSM	0x0835
/** DevInit: period latch and frequency buckets. */
#define LOG_ID_DEVINIT_CAL2	0x0836
/** DevInit: tag, time in µs, key DevInit registers. */
#define LOG_ID_DEVINIT_STATE2	0x0837
/** DevInit: tag, wait (experiment 007) or ``0x200a2`` (experiment 008), ``e3``, ``e5``, counters. */
#define LOG_ID_DEVINIT_LATCH	0x0838
/** DevInit: tag, time in µs, step 3.5 registers (experiment 007). */
#define LOG_ID_DEVINIT_REGS	0x0839
/** DevInit phase 0: canary bytes/registers, multiplier, ``0x8000040c``. */
#define LOG_ID_DEVINIT_PHASE0	0x083a
/** DevInit step 3.1 descriptor: index, CSR, value, replaced. */
#define LOG_ID_DEVINIT_DESC	0x083b
/** DevInit step 3.6: rank, ``k``, ``d5`` before, lane 0 ``d0..d4``, ``d5`` now. */
#define LOG_ID_DEVINIT_DQCAL	0x083c
/** DevInit ACSM trial: tag, busy before/after start/after poll, polls, after stop. */
#define LOG_ID_DEVINIT_ACSMTRY	0x083d
/** Retired (lane loop, experiment 009). */
#define LOG_ID_DEVINIT_DQCAL2	0x083e
/** DevInit phase 0: version, canary DMEM, ``0xc00ee``, branch, read-back, multiplier, pair. */
#define LOG_ID_DEVINIT_PHASE0B	0x083f
/** DevInit step 3.6: rank, ``d5``, ``d0..d4`` (packed), ``0x01r0ad``, ``0x01r0af``. */
#define LOG_ID_DEVINIT_DQCAL3	0x0840
/** End of DevInit: ``0xc0086``, ``0x20060``, ``0x20011``, ``0x2000a``, ``0x20187``. */
#define LOG_ID_DEVINIT_END	0x0841
/** Quickboot DLL: ``0x20009``, ``0x20049``, ``0x200cf``, ``0x2004e+ps``, ``0x01r0ad/0af`` rank 0, ``0x2000a``, ``0x20060``. */
#define LOG_ID_QB_DLL		0x0842
/** Quickboot DLL probe: tag, time in µs, ``0x200cf``, ``0x2004e+ps``, ``0x20049``, ``0x200c3``. */
#define LOG_ID_QB_DLLPROBE	0x0843
/** RdDQS probe: tag, x, polls, the 9 lane results of ``0x01<d><l>b7`` (packed). */
#define LOG_ID_RDDQS_PROBE	0x0844

/* see common/log.c */
void log_stream(uint8_t level, uint16_t id, const uint32_t *p, uint16_t len);
void log_words(uint8_t level, uint16_t id, int n, ...);
int log_enabled(uint8_t level);

#endif
