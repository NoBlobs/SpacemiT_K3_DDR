// SPDX-License-Identifier: GPL-2.0-or-later
/* Exercise the firmware routines against a register file on the host. */
#include <stdint.h>
#include "check.h"
#include "common/msgblk_fields.h"
#define HAL_MMIO_H
static uint16_t regs[0xd0000], sram[2048];
static uint8_t mb[1024];
static unsigned int starts, writes, pulses, streams;
static uint8_t mrr_order[25];
static unsigned int mrr_count, mr14_writes;
static unsigned int pattern_writes, paired_shots;
static uint16_t a, b, mask;
static int duty_mode, no_eye;
static unsigned int mr24[4], gains_seen, dbi_on, dbi_off;

/**
 * Simulate AN20 transfers. Each byte has a distinct target. Codes 2 and 3
 * on dbyte 0 tie on worst width, and only code 3 improves the sum.
 *
 * Args:
 *     stop: Last slot of the burst being launched.
 */
static void simulate_duty(unsigned int stop)
{
	if (stop == 3 && ((sram[0] >> 7) & 127) == 46) {
		CHECK(regs[0x1f001] == 1);
		if ((sram[4] >> 7) & 4)
			dbi_on++;
		else
			dbi_off++;
		return;
	}
	if (stop == 3 && ((sram[0] >> 7) & 127) == 24) {
		unsigned int op = (sram[4] >> 7) & 127;

		CHECK(sram[11] == 0x7b00 && sram[15] == 0x0c00);
		if (regs[0x20072] && regs[0x20073])
			gains_seen |= 1u << (op & 3u);
		for (unsigned int u = 0; u < 4; u++)
			if ((regs[0x20072 + (u >> 1)] & (1u << (u & 1))) &&
			    ((sram[0] >> 14) & (1u << (u & 1))))
				mr24[u] = op;
		return;
	}
	if (stop != 217 && stop != 221)
		return;
	unsigned int rank = sram[4 * (stop == 217 ? 209 : 205)] >> 15;
	for (unsigned int d = 0; d < 4; d++) {
		unsigned int base = 0x10000 + (d << 12);
		unsigned int edge = regs[base + 0xfb5] == 0x2801 ? 0 : 1;
		unsigned int reg = regs[0x1f001] ? 0x28 : stop == 217 ? 0x10 + 2 * edge : 0x26;
		unsigned int tap = regs[base + 0xf00 + rank + reg];
		unsigned int code = regs[base + rank + (stop == 217 ? 0x62 : 0x5e)] & 15;
		unsigned int target = 3 + d + rank;

		if (duty_mode == 3) {
			code = mr24[(d & 2) + rank] & 3;
			target = (d + rank) & 3;
		}
		for (unsigned int l = 0; l < 9; l++) {
			unsigned int width = code == target ? 30 : 10;

			if (duty_mode != 3 && !d && !rank && code == 2)
				width = 30;
			if (duty_mode != 3 && !d && !rank && code == 3 && l)
				width = 32;
			if (duty_mode != 3 && d == 1 && code == target + 1)
				width = 30;
			int pass = tap >= 10 && tap <= 10 + width && !(no_eye && d == 1);
			regs[base + (l << 8) + 0xb7] = pass ? 0 : 1024;
			regs[base + (l << 8) + 0xb8] = pass ? 1024 : 0;
		}
	}
}
static int emulate_rdc, emulate_mrl, emulate_fsp;
static unsigned int mrl_count[2], threshold[2], switches;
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
	if ((emulate_rdc || duty_mode) && (i & 0xf0f00) == 0x10f00)
		for (unsigned int l = 0; l < 8; l++)
			regs[(i & ~0xf00u) | (l << 8)] = val;
	if (i == 0x2f0a0 && val)
		pulses++;
	if (i == 0x20020 && val) {
		if ((regs[0x20007] & 0x100) && regs[0x20023] == 3 && !regs[0x20022]) {
			unsigned int op = ((sram[4] >> 7) & 0x7f) | ((sram[4] & 0x40) << 1);
			unsigned int ma = (sram[0] >> 7) & 0x7f;

			CHECK(sram[3] == 0x10 && sram[7] == 0x10);
			CHECK(sram[11] == 0x7b00 && sram[15] == 0x400);
			if (ma == 14) {
				CHECK(op == (mr14_writes ? 0x28 : 0x29));
				for (unsigned int l = 0; l < 8; l++)
					regs[0x12073 + (l << 8)] = (op >> l) & 1;
				mr14_writes++;
			} else {
				static const uint8_t order[] = { 20, 33, 34, 31, 32 };
				static const uint8_t values[][5] = {
					{ 2 }, { 2, 0xff, 0xff }, { 2 }, { 2, 0x36, 0xa5, 0xaa, 0xaa }
				};
				unsigned int j = pattern_writes++ % 20;

				CHECK(ma == order[j % 5] && op == values[j / 5][j % 5]);
			}
		}
		if (pattern_writes && regs[0x20022] == 200 && regs[0x20023] == 217) {
			CHECK(regs[0x1f00a] == 1);
			if (regs[0x20007] & 0x100) {
				CHECK(regs[0x20041] == 1);
			} else {
				CHECK(!regs[0x20041]);
				for (unsigned int k = 0; k < 8; k++)
					CHECK(regs[0x70f24 + k] == ((paired_shots & 16) ? 0xffff : 0));
				paired_shots++;
			}
		}
		if ((regs[0x20007] & 0x100) && regs[0x20023] == 17) {
			CHECK(regs[0x1f00a] == 0);
			if (mrr_count < sizeof(mrr_order))
				mrr_order[mrr_count++] = (sram[40] >> 7) & 0x7f;
		}
		if (duty_mode)
			simulate_duty(regs[0x20023]);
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
		if (emulate_fsp && regs[0x20023] == 11) {
			CHECK(regs[0x20042] == 0x108 && regs[0x20044] == 6);
			CHECK(regs[0x20015] == switches);
			CHECK(regs[0x1f00b] == (switches ? 0 : 2));
			CHECK(regs[0x1f005] == (switches ? 0 : 1));
			switches++;
		}
		if (emulate_mrl) {
			unsigned int rank = sram[4] >> 15;
			unsigned int cand = regs[0x2f00d];

			CHECK(regs[0x20022] == 0 && regs[0x20023] == 19);
			CHECK(regs[0x20027] == ((mb[MB_MsgMisc] & 4) ? 0 : 15));
			CHECK(sram[4] == (rank ? 0x801c : 0x401c));
			CHECK(sram[7] == (rank ? 16 : 0));
			CHECK(!sram[0] && sram[3] == 0x400 && sram[51] == 0x2e00);
			for (unsigned int k = 60; k < 80; k++)
				CHECK(!sram[k]);
			if (rank)
				CHECK(!mrl_count[0]);
			if (!rank && !mrl_count[0] && mrl_count[1])
				CHECK(cand == threshold[1]);
			mrl_count[rank]++;
			/* Rank 1 exists only on B. Ignore stale errors on A. */
			regs[0x100bd] = rank ? 1 : 0;
			regs[0x130bd] = cand < threshold[rank] ? 0x100 : 0;
		}
		starts++;
		a = regs[0x20072];
		b = regs[0x20073];
		mask = regs[0x2007a];
	}
}

#include "train/acsm.c"
#include "train/dca.c"
#include "train/lpca.c"
#undef DB_CSR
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
	CHECK(stage_phy_rddca(&c) == TRAIN_OK); /* RDQS disabled. */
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
	c.freq = 6400;
	mb[MB_DfiFreqRatio] = 4;
	sram[884] = 0xffff;
	CHECK(stage_wrdq(&c) == TRAIN_FAIL);
	CHECK(!sram[884] && regs[0x20023] == 221 && regs[0x7f060] == 0x8c);
	sram[840] = 0xffff;
	CHECK(!acsm_load_burst_1d_rdc_ps(0, 1) && !sram[840]);
	CHECK(mb[MB_CsTestFail] == 1 && regs[0x2006e] == 1);
	CHECK(regs[0x1f001] == 0 && regs[0x1f0b9] == 0xff);
	CHECK(sram[8] == acsm_mrw1(1, 46) && sram[12] == acsm_mrw2(1, 0));

	emulate_fsp = 1;
	mb[MB_MR1_A0] = 0x58;
	mb[MB_MR20_A0] = 2;
	regs[0x1f00b] = 2;
	regs[0x1f005] = 1;
	CHECK(!cold_ca_batches(&c, 0, 1, 1));
	CHECK(switches == 2 && !regs[0x20042] && !regs[0x20044]);
	emulate_fsp = 0;

	emulate_mrl = 1;
	threshold[1] = 3;
	threshold[0] = 5;
	mb[MB_DFIMRLMargin] = 2;
	CHECK(stage_mxrdlat(&c) == TRAIN_OK);
	CHECK(mrl_count[1] == 4 && mrl_count[0] == 3);
	CHECK(regs[0x2f00d] == 7 && regs[0x10000] == 7 && regs[0x13000] == 7);
	CHECK(!regs[0x1f0b3] && !regs[0x1f0b4] && !regs[0x1f0b1]);
	mb[MB_MsgMisc] = 4;
	mb[MB_DFIMRLMargin] = 30;
	mrl_count[0] = mrl_count[1] = 0;
	CHECK(stage_mxrdlat(&c) == TRAIN_OK && regs[0x2f00d] == 31);
	mrl_count[0] = mrl_count[1] = 0;
	threshold[0] = 32;
	CHECK(stage_mxrdlat(&c) == TRAIN_FAIL && mrl_count[0] == 29);
	CHECK(!regs[0x1f0b1]);
	emulate_mrl = 0;
	mb[MB_MsgMisc] = 0;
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
	emulate_rdc = 0;
	c.cs_b = 3;
	for (unsigned int d = 0; d < 4; d++) {
		unsigned int base = 0x10000 + (d << 12);
		regs[base + 0xad] = 5;
		regs[base + 0xd5] = 1;
		regs[base + 0x62] = 0x0366;
		regs[base + 0x64] = 0x0566;
		regs[base + 0x80] = 0x11 + d;
	}
	duty_mode = 1;
	CHECK(stage_phy_rddca(&c) == TRAIN_OK);
	CHECK(regs[0x10062] == 0x0393 && regs[0x10064] == 0x0539);
	CHECK(regs[0x11062] == 0x0384 && regs[0x13063] == 0x57);
	CHECK(regs[0x10010] == 48 && regs[0x10080] == 0x11);
	duty_mode = 2;
	CHECK(stage_phy_wrdca(&c) == TRAIN_OK);
	CHECK(regs[0x1005e] == 0x93 && regs[0x1305f] == 0x57);
	CHECK(regs[0x1105f] == 0); /* A1 absent */
	duty_mode = 3;
	mb[MB_MR3_A0] = 0xc0;
	regs[0x10026] = 0x3a;
	regs[0x10028] = 0x5a;
	CHECK(stage_dram_dfe(&c) == TRAIN_OK);
	CHECK(dbi_on == 8 && dbi_off == 8 && regs[0x1f001] == 0);
	CHECK(regs[0x10026] == 0x3a && regs[0x10028] == 0x5a);
	mb[MB_MR3_A0] = 0;
	CHECK(gains_seen == 15 && mr24[0] == 0x10 && mr24[2] == 0x32 && mr24[3] == 0x03);
	CHECK(mb[MB_TrainedDRAMDFE_A0] == 0x10 && mb[MB_MR24_B0] == 0x32);
	CHECK(mb[MB_TrainedDRAMDFE_B1] == 0x03 && !mb[MB_MR24_A1]);
	no_eye = 1;
	CHECK(stage_dram_dfe(&c) == TRAIN_FAIL);
	CHECK(mr24[0] == 0x10 && mr24[2] == 0x32 && mr24[3] == 0x03);
	duty_mode = 2;
	regs[0x1005e] = 0x1234;
	CHECK(stage_phy_wrdca(&c) == TRAIN_FAIL && regs[0x1005e] == 0x1234);
	regs[0x20021] = 0;
	CHECK(stage_phy_rddca(&c) == TRAIN_FAIL && regs[0x10062] == 0x0393);
	CHECK(regs[0x10010] == 48 && regs[0x10080] == 0x11);
	duty_mode = 0;
	regs[0x20021] = 1;
	unsigned int before = starts;
	regs[0x20007] = 0x42;
	regs[0x20041] = 0;
	unsigned int pulses_before_mrr = pulses;
	for (unsigned int l = 0; l < 8; l++) {
		regs[0x12080 + l] = l;
		regs[0x12073 + (l << 8)] = (0x28 >> l) & 1;
	}
	CHECK(!mrr_probe(0, 0, 1, 1, 12));
	CHECK(mr14_writes == 2);
	CHECK(mrr_count == 18 && mrr_order[14] == 8 && mrr_order[15] == 8);
	for (unsigned int i = 8; i < 14; i++)
		CHECK(mrr_order[i] == 14);
	CHECK(pulses == pulses_before_mrr + 30);
	CHECK(starts == before + 176 && !regs[0x12072] && !regs[0x13072]);
	CHECK(sram[840] == 0x8050 && sram[841] == 0x0803 && sram[843] == 0x7f10);
	CHECK(pattern_writes == 20 && paired_shots == 128);
	CHECK(regs[0x70024] == 0xa536 && regs[0x70124] == 0x5ac9);
	CHECK(sram[40] == 0x8718 && sram[41] == 3);
	regs[0x12073] = 1; /* Baseline mismatch must suppress both writes. */
	CHECK(!mrr_probe(0, 0, 1, 1, 12) && mr14_writes == 2);
	CHECK(regs[0x1f00a] == 1);
	regs[0x20021] = 0;
	CHECK(mrr_probe(0, 0, 1, 0, 3) == -1 && regs[0x1f00a] == 1);
	CHECK(sram[3] == 0x80 && sram[36] == 0x402c && sram[37] == 0xd00 && sram[38] == 0xd0);
	CHECK(sram[40] == 0x4418 && sram[41] == 3 && sram[43] == 0x7f00);
	CHECK(regs[0x20007] == 0x42 && !regs[0x20041]);
	CHECK(mrr_probe(0, 0, 1, 1, 12) == -1);
	CHECK(sram[36] == 0x802c && sram[39] == 0x10 && sram[40] == 0x8418 && sram[43] == 0x7f10);
	CHECK_DONE("test_training");
}
