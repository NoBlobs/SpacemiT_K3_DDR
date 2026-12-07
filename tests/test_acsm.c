/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Copyright (C) 2026 Thalles Campagnani */
#include "check.h"
#include "train/acsm.h"

int main(void)
{
	uint16_t s[8], zq[48], p0[20][4], rdc[10][4];
	uint16_t hw[8] = { 1, 0, 0, 0x28, 0, 3, 0, 0 };

	/* 1. SRX broadcast */
	acsm_pack_srx(s);
	CHECK(s[0] == 0xc028u && s[1] == 0 && s[2] == 0 && s[3] == 0x0010u);
	CHECK(s[4] == 0 && s[5] == 0 && s[6] == 0 && s[7] == 0);

	/* General pair packer matches SRX */
	acsm_pack_pair(hw, s);
	CHECK(s[0] == 0xc028u && s[3] == 0x0010u);

	/* 2. MR19 = 0x10 broadcast: c9d8 0000 0000 0000 c808 0000 0000 0000 */
	acsm_pack_mrw(3, 19, 0x10, s);
	CHECK(s[0] == 0xc9d8u && s[1] == 0 && s[2] == 0 && s[3] == 0);
	CHECK(s[4] == 0xc808u && s[5] == 0 && s[6] == 0 && s[7] == 0);

	/* 3. 2-unit inter-MRW NOP */
	acsm_pack_nop(acsm_nop_count(17, 8), s);
	CHECK(s[3] == 0x2b00u && s[7] == 0x0000u);

	/* 4. 16-unit post-ZQ NOP */
	acsm_pack_nop(acsm_nop_count(16, 1), s);
	CHECK(s[3] == 0x7b00u && s[7] == 0x0400u);

	/* 5. ZQCAL MPC Variant 1 */
	acsm_pack_zq_mpc_v1(zq);
	CHECK(zq[3] == 0x4b00u && zq[7] == 0x0000u);
	CHECK(zq[8] == 0xf870u && zq[11] == 0x0010u && zq[12] == 0x0306u);
	CHECK(zq[19] == 0x7b00u && zq[23] == 0x0400u);
	CHECK(zq[27] == 0x7b00u && zq[31] == 0x0400u);
	CHECK(zq[35] == 0x0000u && zq[39] == 0x0000u);
	CHECK(zq[43] == 0x1b00u && zq[47] == 0x0400u);

	/* 6. Entry-200 Pattern 0 burst (Rank 0 = cs 1, Rank 1 = cs 2) */
	acsm_pack_burst_p0(2, p0);
	CHECK(p0[5][0] == 0x801cu && p0[5][1] == 0x00d0u && p0[5][3] == 0x0010u);
	CHECK(p0[6][0] == 0x8060u && p0[6][1] == 0x0084u && p0[6][3] == 0x7f10u);
	acsm_pack_burst_p0(1, p0);
	CHECK(p0[5][0] == 0x401cu && p0[13][0] == 0x402cu);

	/* 1D RDC burst */
	acsm_pack_burst_1d_rdc(1, rdc);
	CHECK(rdc[4][0] == 0x400cu && rdc[5][0] == 0x4050u);

	/* BitTimeControl repeat formula */
	CHECK(acsm_repeat_20027(0x01, 0x00, 1) == 0x000fu);
	CHECK(acsm_repeat_20027(0x01, 0x03, 1) == 0x0007u);
	CHECK(acsm_repeat_20027(0x01, 0x03, 0) == 0x000fu);
	CHECK(acsm_repeat_20027(0x05, 0x03, 1) == 0x0000u);

	{
		uint16_t rb[ACSM_RXEN_SLOTS_MAX][4];

		/* docsClean/07 e56f1e7 RxEn mode 0 slot-0 bursts */
		CHECK(acsm_pack_rxen_burst(0, 1, rb) == 34);
		CHECK(rb[1][0] == 0x404cu && rb[1][1] == 0xd000u && rb[1][2] == 1u && rb[1][3] == 0);
		CHECK(rb[6][0] == 0x4050u && rb[6][1] == 3u && rb[6][3] == 0x0400u);
		CHECK(rb[10][3] == 0x2e00u && rb[16][3] == 0x0480u && rb[22][3] == 0x2f00u);
		CHECK(rb[28][0] == 0x407cu && rb[32][0] == 0x4000u && rb[32][2] == 1u);
		CHECK(rb[33][0] == 0 && rb[33][3] == 0);
		CHECK(acsm_pack_rxen_burst(0, 2, rb) == 34);
		CHECK(rb[1][0] == 0x804cu && rb[1][3] == 0x0010u && rb[6][3] == 0x0410u);
		CHECK(rb[28][3] == 0x0010u && rb[32][3] == 0x0010u && rb[10][3] == 0x2e00u);
		CHECK(acsm_pack_rxen_burst(1, 2, rb) == 36);
		CHECK(rb[6][0] == 0 && rb[6][3] == 0x0400u);
		CHECK(rb[7][0] == 0x8050u && rb[7][1] == 3u && rb[7][3] == 0x0010u);
		CHECK(rb[9][0] == 0x8050u && rb[9][3] == 0x0010u);
		CHECK(rb[12][3] == 0x2e00u && rb[30][0] == 0x807cu && rb[34][0] == 0x8000u);
	}

	CHECK_DONE("test_acsm");
}	
