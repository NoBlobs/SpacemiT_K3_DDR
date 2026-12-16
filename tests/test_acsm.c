/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Copyright (C) 2026 Thalles Campagnani */
#include "check.h"
#include "train/acsm.h"

/* Independent expansion of the tables in appendix-wrlvl-rdc.md, 5abb35f. */
static void check_wrlvl(unsigned int rank)
{
	uint16_t a[26][4] = {
		[4] = {0, 0x4000, 0, 0x400}, [6][3] = 0x400, [8][3] = 0x5f00,
		[9][3] = 0x1000, [10] = {1, 3, 0, 0x400}, [12][3] = 0x6f00,
		[13][3] = 0x800, [14][3] = 0x1e80, [16][3] = 0x500,
		[18][3] = 0x400, [20][3] = 0x6b00,
	};
	uint16_t b[376][4] = {0}, out[4];
	const unsigned int markers[] = {4, 6, 14, 18, 22};
	const uint16_t repeat[] = {0x7f00, 0x2400, 0x7e00, 0x400, 0x500, 0};
	const uint16_t capture[] = {0x400, 0, 0x4f00, 0x1400, 0x400, 0, 0x6f00,
		0x800, 0x400, 0, 0x6f00, 0x800, 0x1e80, 0, 0x500, 0};
	unsigned int i, j;

	uint16_t mr[32], expected[32] = {
		[3] = 0x4b00, [8] = rank ? 0xac58 : 0x6c58,
		[11] = rank << 4, [12] = 0x060c, [16] = rank ? 0x8408 : 0x4408,
		[19] = rank << 4, [20] = 0x13a7, [27] = 0x5b00,
	};
	lpca_mr12(1u << rank, 0x27, mr);
	for (i = 0; i < 32; i++)
		CHECK(mr[i] == expected[i]);
	acsm_mr3_preamble(1u << rank, mr);
	CHECK(mr[0] == (rank ? 0x9c38 : 0x5c38));
	CHECK(mr[4] == (rank ? 0xa040 : 0x6040));
	CHECK(mr[3] == rank << 4 && mr[7] == rank << 4);
	CHECK(!(mr[1] | mr[2] | mr[5] | mr[6]));
	acsm_slow_mrw(3, 16, 0xc5, mr);
	CHECK(mr[0] == 0xec58 && mr[4] == 0x0810);
	CHECK(mr[8] == 0xe448 && mr[12] == 0x22c5);
	CHECK(mr[3] == 0x10 && mr[11] == 0x10);
	acsm_pack_nop(23, mr);
	CHECK(mr[3] == 0x7b00 && mr[7] == 0x0800);
	CHECK(wrlvl_delay(0x1c18) == 0x1d8);
	CHECK(wrlvl_delay(0x1c2a) == 0x1ea);

	/* r158 Part A snapshots. Test the starting phase, not the lock. */
	CHECK(wrlvl_b_seed(0x2000) == 0x220);
	CHECK(wrlvl_b_seed(0x1c18) == 0x1f8);
	CHECK(wrlvl_b_seed(0x1c1a) == 0x1fa);
	CHECK(wrlvl_b_seed(0x1c2a) == 0x20a);
	CHECK(wrlvl_b_seed(0x200a) == 0x22a);
	for (i = 0; i < 0x800; i++) {
		uint16_t aa = ((i / 64) << 10) | (i % 64);

		CHECK(wrlvl_b_seed(aa) % 256 == (i + 32) % 256);
		CHECK(wrlvl_b_seed(aa) % 128 == (i + 32) % 128);
	}

	for (i = 0; i < 5; i++)
		a[markers[i]][3] |= rank << 4;
	for (i = 0; i < 376; i += 2)
		b[i][3] = 0x400;
	b[0][3] = b[248][3] = b[374][3] = 0x7f00;
	b[1][3] = b[249][3] = b[375][3] = 0x2400;
	for (i = 0; i < 16; i++) {
		b[27+i][0] = b[303+i][0] = rank ? 0xac58 : 0x6c58;
		b[43+i][0] = b[319+i][0] = rank ? 0x8912 : 0x4912;
		b[59+i][0] = b[335+i][0] = rank ? 0xa448 : 0x6448;
		b[75+i][0] = 0x2448;
		b[232+i][3] = capture[i];
	}
	for (i = 0; i < 48; i++) {
		b[27+i][3] |= rank << 4;
		b[303+i][3] |= rank << 4;
	}
	for (i = 0; i < 6; i++)
		b[98+i][3] = repeat[i];
	for (i = 0; i < 128; i++) {
		b[104+i][1] = i % 16 < 8 ? 0x2000 : 0x1000;
		b[104+i][3] |= rank << 4;
	}
	b[236][0] = 0x81;
	b[236][1] = b[240][1] = 3;
	for (i = 0; i < 26; i++) {
		acsm_wrlvl_a_slot(i, rank + 1, out);
		for (j = 0; j < 4; j++)
			CHECK(out[j] == a[i][j]);
	}
	for (i = 0; i < 376; i++) {
		acsm_wrlvl_b_slot(i, rank + 1, out);
		for (j = 0; j < 4; j++)
			CHECK(out[j] == b[i][j]);
	}
}

int main(void)
{
	uint16_t s[8], zq[48], p0[ACSM_P0_SLOTS][4], rdc[10][4];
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

	/* AN9: exact opening values and check both halves of every NOP. */
	for (unsigned int e = 0; e < 12; e++) {
		static const uint16_t cmd[] = { 0xc558, 0xec88, 0xc958, 0xc888, 0xd758, 0xc008 };

		acsm_rxen_mr_slot(e, 3, 0x59, 0x11, s);
		CHECK(s[1] == 0 && s[2] == 0);
		CHECK(s[0] == ((e & 2u) ? 0 : cmd[e / 4 * 2 + e % 2]));
		CHECK(s[3] == ((e & 2u) ? ((e & 1u) ? 0x0800 : 0x0b00) : 0x10));
		for (unsigned int cs = 1; cs <= 2; cs++) {
			uint16_t got[4];

			acsm_rxen_mr_slot(e, cs, 0x59, 0x11, got);
			CHECK(got[0] == ((e & 2u) ? 0 : ((s[0] & 0x3fffu) | (cs << 14))));
			CHECK(!got[1] && !got[2]);
			CHECK(got[3] == ((e & 2u) ? s[3] : (cs - 1) * 0x10));
		}
	}
	for (unsigned int e = 0; e < 20; e++) {
		static const uint16_t cmd[] = {
			0xca58, 0xc108, 0xd0d8, 0xc008, 0xd158,
			0xc008, 0xcfd8, 0xc008, 0xd058, 0xc008
		};

		acsm_rdc_zero_slot(e, 3, s);
		CHECK(s[1] == 0 && s[2] == 0);
		CHECK(s[0] == ((e & 2u) ? 0 : cmd[e / 4 * 2 + e % 2]));
		CHECK(s[3] == ((e & 2u) ? ((e & 1u) ? 0x0400 : 0x7b00) : 0x10));
	}

	for (unsigned int cs = 1; cs <= 2; cs++) {
		acsm_rxen_mr_slot(1, cs, 0x58, 0x0d, s);
		CHECK(s[0] == (cs << 14) + 0x2c08);
		acsm_rxen_mr_slot(5, cs, 0x58, 0x0d, s);
		CHECK(s[0] == (cs << 14) + 0x0688);
		acsm_rxen_mr_slot(9, cs, 0x58, 0x0d, s);
		CHECK(s[0] == (cs << 14) + 8);
	}

	/* AN4: check all 20 slots, including both R1 companion bits. */
	for (unsigned int cs = 1; cs <= 2; cs++) {
		static const uint16_t cmd[] = {
			0x4a58, 0x4108, 0x50d8, 0x5b08, 0x5158,
			0x52c8, 0x4fd8, 0x5548, 0x5058, 0x5548
		};
		for (unsigned int e = 0; e < 20; e++) {
			acsm_rdc_mrw_slot(e, cs, s);
			CHECK(s[1] == 0 && s[2] == 0);
			if (e & 2u) {
				uint16_t nop = (e & 1u) ? 0x0400 : 0x7b00;

				CHECK(s[0] == 0 && s[3] == nop);
				acsm_rdc_zero_slot(e, cs, s);
				CHECK(!s[0] && !s[1] && !s[2] && s[3] == nop);
				acsm_rdc_ones_slot(e, cs, s);
				CHECK(!s[0] && !s[1] && !s[2] && s[3] == nop);
			} else {
				CHECK(s[0] == cmd[e / 4 * 2 + e % 2] + (cs - 1) * 0x4000);
				CHECK(s[3] == (cs - 1) * 0x10);
			}
		}
	}

	for (unsigned int cs = 1; cs <= 2; cs++) {
		for (unsigned int e = 5; e <= 17; e += 4) {
			acsm_rdc_zero_slot(e, cs, s);
			CHECK(s[0] == (cs << 14) + 8);
			acsm_rdc_ones_slot(e, cs, s);
			CHECK(s[0] == (cs << 14) + (e <= 9 ? 0x3fc8 : 8));
			CHECK(s[3] == (cs - 1) * 0x10);
		}
	}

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

	/* Check every selected slot, including DES, and preserve NOP flags. */
	for (unsigned int cs = 1; cs <= 3; cs++) {
		acsm_pack_burst_p0(cs, p0);
		acsm_pack_burst_1d_rdc(cs, rdc);
		for (unsigned int i = 0; i < ACSM_P0_SLOTS; i++) {
			unsigned int selected = (i >= 4 && i <= 6) || i == 8 ||
						(i >= 12 && i <= 14) || i == 16;

			CHECK((p0[i][0] >> 14) == (selected ? cs : 0));
			CHECK((p0[i][3] & 16u) == (selected && (cs & 2) ? 16u : 0));
			if (i < 10) {
				selected = i >= 4 && i <= 6;
				CHECK((rdc[i][0] >> 14) == (selected ? cs : 0));
				CHECK((rdc[i][3] & 16u) == (selected && (cs & 2) ? 16u : 0));
			}
		}
		CHECK(ACSM_P0_STOP == 221);
		for (unsigned int k = 0; k < 4; k++)
			CHECK(!p0[20][k] && !p0[21][k]);
		CHECK(p0[6][3] >> 8 == 0x7f && rdc[5][3] >> 8 == 0x7f);
	}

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

	{
		uint16_t sb[ACSM_WRLVL_SYNC_SLOTS][4];

		/* docsClean/07 2574eaf WrLvl sync burst */
		acsm_pack_wrlvl_sync(1, sb);
		CHECK(sb[0][0] == 0x4000u && sb[0][1] == 0x4000u && sb[0][2] == 1u && sb[0][3] == 0);
		CHECK(sb[6][3] == 0x2b00u && sb[8][0] == 0x4000u && sb[8][1] == 0 && sb[8][2] == 1u);
		CHECK(sb[1][0] == 0 && sb[11][3] == 0);
		acsm_pack_wrlvl_sync(2, sb);
		CHECK(sb[0][0] == 0x8000u && sb[0][3] == 0x0010u && sb[8][0] == 0x8000u && sb[8][3] == 0x0010u);
		CHECK(sb[6][0] == 0 && sb[6][3] == 0x2b00u);
	}

	{
		uint16_t o[4];

		/* docsClean/07 2137261 WrLvl Part A / Part B */
		acsm_wrlvl_a_slot(10, 1, o);
		CHECK(o[0] == 0x0001u && o[1] == 0x0003u && o[2] == 0 && o[3] == 0x0400u);
		acsm_wrlvl_a_slot(4, 2, o);
		CHECK(o[1] == 0x4000u && o[3] == 0x0410u);
		acsm_wrlvl_a_slot(22, 2, o);
		CHECK(o[3] == 0x0010u);
		acsm_wrlvl_a_slot(14, 1, o);
		CHECK(o[3] == 0x1e80u);
		acsm_wrlvl_b_slot(0, 1, o);
		CHECK(o[3] == 0x7f00u);
		acsm_wrlvl_b_slot(2, 1, o);
		CHECK(o[0] == 0 && o[3] == 0x0400u);
		acsm_wrlvl_b_slot(27, 1, o);
		CHECK(o[0] == 0x6c58u && o[3] == 0);
		acsm_wrlvl_b_slot(27, 2, o);
		CHECK(o[0] == 0xac58u && o[3] == 0x0010u);
		acsm_wrlvl_b_slot(75, 2, o);
		CHECK(o[0] == 0x2448u && o[3] == 0);
		acsm_wrlvl_b_slot(100, 1, o);
		CHECK(o[3] == 0x7e00u);
		acsm_wrlvl_b_slot(106, 2, o);
		CHECK(o[1] == 0x2000u && o[3] == 0x0410u);
		acsm_wrlvl_b_slot(114, 1, o);
		CHECK(o[1] == 0x1000u && o[3] == 0x0400u);
		acsm_wrlvl_b_slot(236, 1, o);
		CHECK(o[0] == 0x0081u && o[1] == 0x0003u && o[3] == 0x0400u);
		acsm_wrlvl_b_slot(240, 1, o);
		CHECK(o[0] == 0 && o[1] == 0x0003u && o[3] == 0x0400u);
		acsm_wrlvl_b_slot(246, 1, o);
		CHECK(o[3] == 0x0500u);
		acsm_wrlvl_b_slot(340, 2, o);
		CHECK(o[0] == 0xa448u);
		acsm_wrlvl_b_slot(353, 1, o);
		CHECK(o[0] == 0 && o[3] == 0);
		CHECK(ACSM_WRLVL_A_SLOTS == 26 && ACSM_WRLVL_B_SLOTS == 376);
		acsm_wrlvl_a_slot(20, 1, o);
		CHECK(o[3] == 0x6b00u);
		acsm_wrlvl_mr18(2, 0xcd, 0, s);
		CHECK(s[0] == 0x8958 && s[4] == 0xa6c8 && s[3] == 16 && s[7] == 16);
		acsm_wrlvl_mr18(1, 0x0d, 1, s);
		CHECK(s[3] == 0x400 && s[4] == 0x4688 && s[7] == 0);
		acsm_wrlvl_mr18(2, 0x0d, 1, s);
		CHECK(s[3] == 0x410 && s[7] == 16);
	}

	for (unsigned int e = 0; e < 18; e++) {
		uint16_t a[4], b[4];
		int marked = e == 4 || e == 8 || e == 9 || e == 10 || e == 12;

		acsm_rdc_slot(e, 1, a);
		acsm_rdc_slot(e, 2, b);
		CHECK((a[0] ^ b[0]) == (marked ? 0xc000 : 0));
		CHECK(a[1] == b[1] && a[2] == b[2]);
		CHECK((a[3] ^ b[3]) == (marked ? 0x10 : 0));
		if (e == 10)
			CHECK(b[0] == 0x8050 && b[1] == 0x0803 && b[3] == 0x7f10);
	}
	check_wrlvl(0);
	check_wrlvl(1);
	CHECK_DONE("test_acsm");
}	
