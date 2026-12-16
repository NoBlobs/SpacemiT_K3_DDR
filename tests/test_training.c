// SPDX-License-Identifier: GPL-2.0-or-later
/* Exercise the firmware routines against a register file on the host. */
#include <stdint.h>
#include "check.h"
#define HAL_MMIO_H
static uint16_t regs[0xd0000], sram[2048];
static uint8_t mb[1024];
static unsigned int starts, writes, pulses, streams;
static uint16_t a, b, mask;
static int emulate_rdc;
#define csr_rd(i) regs[i]
#define rd8(addr) mb[(addr) - 0x80000000u]
#define wr8(addr, val) (rd8(addr) = (val))

/**
 * Read a little-endian halfword from the message block or sequencer.
 *
 * Args:
 *     addr: ARC address.
 *
 * Returns:
 *     Stored halfword.
 */
static uint16_t rd16(uint32_t addr)
{
	if (addr < 0x90000000u)
		return rd8(addr) | (rd8(addr + 1) << 8);
	return sram[(addr - 0x90082000u) / 2];
}

/**
 * Store a halfword in the simulated message block or sequencer.
 *
 * Args:
 *     addr: ARC address.
 *     val: Value to store.
 */
static void wr16(uint32_t addr, uint16_t val)
{
	if (addr < 0x90000000u) {
		wr8(addr, val & 0xff);
		wr8(addr + 1, val >> 8);
	} else {
		sram[(addr - 0x90082000u) / 2] = val;
	}
}

/**
 * Save the effective routing at launch, before the caller restores it.
 *
 * Args:
 *     i: PHY register index.
 *     val: Value written by the firmware.
 */
static void csr_wr(uint32_t i, uint16_t val)
{
	writes++;
	regs[i] = val;
	if (emulate_rdc && (i & 0xf0f00) == 0x10f00)
		for (unsigned int l = 0; l < 8; l++)
			regs[(i & ~0xf00u) | (l << 8)] = val;
	if (i == 0x2f0a0 && val)
		pulses++;
	if (i == 0x20020 && val) {
		if (emulate_rdc && regs[0x20022] == 200 && regs[0x20023] == 217) {
			unsigned int total = (regs[0x20027] + 1u) * 64u;

			for (unsigned int d = 0; d < 2; d++) {
				unsigned int base = 0x10000u + (d << 12);
				unsigned int edge = regs[base + 0xb5] == 0x2801 ? 0 : 2;
				unsigned int tap = regs[base + 0x10 + edge];
				int pass = tap >= 32 + edge && tap <= 64 + edge;

				for (unsigned int l = 0; l < 8; l++) {
					regs[base + (l << 8) + 0xb7] = pass ? 0 : total;
					regs[base + (l << 8) + 0xb8] = pass ? total : 0;
				}
			}
		}
		starts++;
		a = regs[0x20072];
		b = regs[0x20073];
		mask = regs[0x2007a];
	}
}

#include "train/acsm.c"
#include "train/dca.c"
#include "train/mxrdlat.c"
#include "train/eye_stream.c"
#include "train/wrdq.c"
#undef NMAIN
#include "train/rddqs.c"

/**
 * Ignore simulated time.
 *
 * Args:
 *     ticks: Requested delay.
 */
void timer_delay_ticks(uint32_t ticks)
{
	(void)ticks;
}

/**
 * Model the HDT threshold used by the logger.
 *
 * Args:
 *     level: Message verbosity.
 *
 * Returns:
 *     Non-zero for an enabled level.
 */
int log_enabled(uint8_t level)
{
	return level < mb[MB_HdtCtrl];
}

/**
 * Count enabled contour records.
 *
 * Args:
 *     level: Message verbosity.
 *     id: Stream ID.
 *     n: Payload size (unused).
 *     ...: Payload (unused).
 */
void log_words(uint8_t level, uint16_t id, int n, ...)
{
	(void)n;
	if (log_enabled(level) && id >= 0x76 && id <= 0x78)
		streams++;
}

/**
 * Run the channel routing, comparator, contour and stage status checks.
 *
 * Returns:
 *     Zero when all assertions pass, one otherwise.
 */
int main(void)
{
	const uint8_t ma[5] = { 14, 15, 12, 17, 24 }, op[5] = { 7, 8, 9, 10, 11 };
	struct train_ctx c = { .cs_a = 1, .cs_b = 3 };
	struct eye_contour contour = { .nrows = 2 };
	struct eye_pick pick = { 0 };

	CHECK(acsm_mrw_burst(0, 1, 1, ma, op, 5, NULL) == -1);
	CHECK(acsm_mrw_burst(0, 1, 1, ma, op, 0, NULL) == -1);
	CHECK(stage_mxrdlat(&c) == TRAIN_NOT_IMPLEMENTED);
	CHECK(stage_phy_rddca(&c) == TRAIN_NOT_IMPLEMENTED);
	CHECK(stage_phy_wrdca(&c) == TRAIN_NOT_IMPLEMENTED);
	CHECK(stage_dram_dfe(&c) == TRAIN_NOT_IMPLEMENTED);
	CHECK(!writes);
	regs[0x20072] = 1;
	regs[0x20073] = 3;
	regs[0x2007a] = 5;
	regs[0x2007e] = 6;
	for (unsigned int u = 0; u < 4; u++) {
		unsigned int cs = 1u << (u & 1u);

		CHECK(train_present(&c, u) == (u != 1));
		regs[0x20021] = u != 1; /* Force a timeout on the second call. */
		CHECK(acsm_unit_mrw(0, 1, u, ma, op, 4, NULL) == (u == 1 ? -1 : 0));
		CHECK(a == (u < 2 ? cs : 0) && b == (u >= 2 ? cs : 0));
		CHECK(mask == (u < 2 ? 0xf0 : 0x0f));
		CHECK(regs[0x20023] == 17 && sram[56] == acsm_mrw1(cs, ma[3]));
		CHECK(regs[0x20072] == 1 && regs[0x20073] == 3);
		CHECK(regs[0x2007a] == 5 && regs[0x2007e] == 6);
	}
	CHECK(starts == 4 && pulses == 8);
	regs[0x120bc] = 0x1ff;
	regs[0x120b8] = 1024;
	regs[0x121b7] = 1;
	regs[0x121b8] = 1023;
	CHECK(acsm_fail_mask(0, 2, 3) == 6); /* pass, mismatch, no samples */
	mb[MB_Train2DMisc] = 1;
	mb[MB_HdtCtrl] = HDT_DETAIL;
	eye_stream_contour(0, 0, 0, 0, &contour, 0, &pick);
	CHECK(!streams);
	mb[MB_HdtCtrl]++;
	eye_stream_contour(0, 0, 0, 0, &contour, 0, &pick);
	CHECK(streams == 4);
	mb[MB_Disable2D] = 1;
	CHECK(stage_wrdq(&c) == TRAIN_FAIL);
	CHECK(mb[MB_CsTestFail] == 1 && regs[0x2006e] == 1);
	CHECK(regs[0x1f001] == 0 && regs[0x1f0b9] == 0xff);
	CHECK(sram[8] == acsm_mrw1(1, 46) && sram[12] == acsm_mrw2(1, 0));
	/* Synthetic rising and falling windows on a single-rank channel.
	 * Inactive dbytes have invalid calibration and must be ignored. */
	c.cs_b = 0;
	mb[MB_CsTestFail] = 0;
	for (unsigned int d = 0; d < 2; d++) {
		regs[0x100ad + (d << 12)] = 5;
		regs[0x100d5 + (d << 12)] = 1;
	}
	emulate_rdc = 1;
	CHECK(stage_rddqs(&c) == TRAIN_OK);
	CHECK(regs[0x10010] == 48 && regs[0x11712] == 50);
	CHECK_DONE("test_training");
}
