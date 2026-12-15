// SPDX-License-Identifier: GPL-2.0-or-later
#include "check.h"
#include "train/rxen.h"

int main(void)
{
	struct train_ctx c = { .cs_a = 3, .cs_b = 3 };
	uint8_t done[2] = { 0xe, 0xf };

	CHECK(rxen_status(&c, done) == TRAIN_PARTIAL); /* r96 */
	done[0] = 0xf;
	CHECK(rxen_status(&c, done) == TRAIN_OK); /* r95, r97 */
	done[1] = 3;
	CHECK(rxen_status(&c, done) == TRAIN_PARTIAL);
	c.cs_b = 1;
	CHECK(rxen_status(&c, done) == TRAIN_OK);
	c.cs_a = 1;
	done[1] = 0;
	CHECK(rxen_status(&c, done) == TRAIN_OK);
	c.cs_b = 3;
	done[1] = 12;
	CHECK(rxen_status(&c, done) == TRAIN_OK);
	uint8_t hist = 0xff;
	for (int i = 0; i < 2; i++) {
		CHECK(!rxen_match(&hist, 0));
		CHECK(!rxen_match(&hist, 0));
		CHECK(rxen_match(&hist, 0));
		CHECK(!rxen_match(&hist, 8));
	}
	CHECK_DONE("test_rxen");
}
