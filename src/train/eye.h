/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Copyright (C) 2026 Thalles Campagnani */
/*
 * Training engine: candidate evaluation and eye construction, after the
 * three-level model of docsClean/07 ("Concrete three-level eye acceptance
 * model", a recommended design, not recovered reference behaviour).
 *
 *   level 1  one point (delay, vref): N transfers, PASS only with zero errors;
 *   level 2  longest contiguous PASS window on the delay axis and its centre,
 *            or the 2D point with the best weighted margin;
 *   level 3  margins min(c - L, R - c) and their minimum over a group.
 *
 * Pure code on an explicit context: no MMIO, no global state. A stage
 * supplies the transfer-and-compare callback. Scan boundaries count as
 * failing coordinates just outside the scan (our policy; docsClean/07 leaves
 * truncated eyes open), so a margin is never larger than what was observed.
 */
#ifndef TRAIN_EYE_H
#define TRAIN_EYE_H

#include <stdint.h>

#define EYE_MAX_DELAY	128	/* samples on the delay axis */
#define EYE_MAX_VREF	64	/* samples on the voltage axis */

/* One delay scan: bit i set = sample i passed. */
struct eye_row {
	uint32_t w[EYE_MAX_DELAY / 32];
};

/* Inclusive sample window; left > right means "no passing sample". */
struct eye_win {
	int16_t left, right;
};

/* A scan axis: sample i is the coordinate lo + i * step, i < n. */
struct eye_axis {
	uint16_t lo;
	uint8_t step;
	uint8_t n;
};

/*
 * One transfer of the training pattern at (delay, vref), both in axis
 * coordinates. Returns the number of bit errors, or a negative value to abort
 * the scan (hardware error).
 */
typedef int (*eye_eval_fn)(void *ctx, unsigned int delay, unsigned int vref);

static inline uint16_t eye_coord(const struct eye_axis *a, unsigned int i)
{
	return (uint16_t)(a->lo + i * a->step);
}

/* Transfers per point: base * 2^BitTimeControl[2:0]. */
static inline uint32_t eye_samples(uint32_t base, uint8_t bit_time_control)
{
	return base << (bit_time_control & 0x7);
}

static inline void eye_row_clear(struct eye_row *r)
{
	unsigned int i;

	for (i = 0; i < EYE_MAX_DELAY / 32; i++)
		r->w[i] = 0;
}

static inline void eye_row_set(struct eye_row *r, unsigned int i)
{
	if (i < EYE_MAX_DELAY)
		r->w[i >> 5] |= 1u << (i & 31);
}

static inline int eye_row_get(const struct eye_row *r, unsigned int i)
{
	return i < EYE_MAX_DELAY && ((r->w[i >> 5] >> (i & 31)) & 1u);
}

/* Level 1: 1 = PASS (zero errors in n transfers), 0 = FAIL, -1 = abort. */
static inline int eye_point(eye_eval_fn fn, void *ctx, unsigned int delay,
			    unsigned int vref, uint32_t n)
{
	uint32_t i;

	for (i = 0; i < n; i++) {
		int e = fn(ctx, delay, vref);

		if (e < 0)
			return -1;
		if (e)
			return 0;
	}
	return 1;
}

/* Scan the delay axis at one vref. Returns the number of PASS samples or -1. */
static inline int eye_scan_1d(eye_eval_fn fn, void *ctx, const struct eye_axis *a,
			      unsigned int vref, uint32_t n, struct eye_row *row)
{
	unsigned int i, cnt = a->n > EYE_MAX_DELAY ? EYE_MAX_DELAY : a->n;
	int pass = 0;

	eye_row_clear(row);
	for (i = 0; i < cnt; i++) {
		int r = eye_point(fn, ctx, eye_coord(a, i), vref, n);

		if (r < 0)
			return -1;
		if (r) {
			eye_row_set(row, i);
			pass++;
		}
	}
	return pass;
}

static inline int eye_win_width(struct eye_win w)
{
	return w.left > w.right ? 0 : w.right - w.left + 1;
}

/*
 * Level 2: longest contiguous PASS run among samples 0..n-1 (the first one
 * on a tie). Shorter runs, including isolated noise islands, are ignored.
 */
static inline struct eye_win eye_longest_run(const struct eye_row *r, unsigned int n)
{
	struct eye_win best = { 0, -1 };
	int start = -1;
	unsigned int i;

	if (n > EYE_MAX_DELAY)
		n = EYE_MAX_DELAY;
	for (i = 0; i <= n; i++) {
		int p = i < n && eye_row_get(r, i);

		if (p && start < 0)
			start = (int)i;
		if (!p && start >= 0) {
			if ((int)i - start > eye_win_width(best)) {
				best.left = (int16_t)start;
				best.right = (int16_t)(i - 1);
			}
			start = -1;
		}
	}
	return best;
}

/* Midpoint sample of a window (rounded down). */
static inline int eye_win_center(struct eye_win w)
{
	return (w.left + w.right) / 2;
}

/*
 * Margin of c inside w, in samples: distance to the nearest failing sample
 * (L = left - 1, R = right + 1). 0 if c is outside w.
 */
static inline int eye_margin(int c, struct eye_win w)
{
	int l, r;

	if (c < w.left || c > w.right)
		return 0;
	l = c - w.left + 1;
	r = w.right - c + 1;
	return l < r ? l : r;
}

/* Level 2 acceptance of a 1D window. */
static inline int eye_win_ok(struct eye_win w, unsigned int w_min)
{
	return eye_win_width(w) >= (int)w_min && eye_win_width(w) > 0;
}

/* A 2D scan: row[v] is the delay scan at voltage sample v. */
struct eye_2d {
	struct eye_row row[EYE_MAX_VREF];
	uint8_t nd, nv;
};

struct eye_pick {
	uint8_t found;
	uint8_t d, v;		/* selected sample indices */
	uint8_t dm, vm;		/* delay and voltage margins, in samples */
	uint32_t score;
};

/* Scan nv voltages x nd delays. Returns the number of PASS points or -1. */
static inline int eye_scan_2d(eye_eval_fn fn, void *ctx, const struct eye_axis *da,
			      const struct eye_axis *va, uint32_t n, struct eye_2d *e)
{
	unsigned int v;
	int total = 0;

	e->nd = da->n > EYE_MAX_DELAY ? EYE_MAX_DELAY : da->n;
	e->nv = va->n > EYE_MAX_VREF ? EYE_MAX_VREF : va->n;
	for (v = 0; v < e->nv; v++) {
		int r = eye_scan_1d(fn, ctx, da, eye_coord(va, v), n, &e->row[v]);

		if (r < 0)
			return -1;
		total += r;
	}
	return total;
}

/* Margins of point (d, v): distance to the nearest FAIL or scan boundary. */
static inline void eye_margins_2d(const struct eye_2d *e, unsigned int d, unsigned int v,
				  uint8_t *dm, uint8_t *vm)
{
	unsigned int l = 0, r = 0, u = 0, w = 0;

	while (d >= l + 1 && eye_row_get(&e->row[v], d - l - 1))
		l++;
	while (d + r + 1 < e->nd && eye_row_get(&e->row[v], d + r + 1))
		r++;
	while (v >= w + 1 && eye_row_get(&e->row[v - w - 1], d))
		w++;
	while (v + u + 1 < e->nv && eye_row_get(&e->row[v + u + 1], d))
		u++;
	*dm = (uint8_t)((l < r ? l : r) + 1);
	*vm = (uint8_t)((w < u ? w : u) + 1);
}

/*
 * Level 2 in 2D: the PASS point with the highest
 * delay_margin * wd + voltage_margin * wv (both weights 0 -> both 1).
 * Ties: larger smaller-margin, then lower v, then lower d.
 */
static inline struct eye_pick eye_pick_2d(const struct eye_2d *e, uint8_t wd, uint8_t wv)
{
	struct eye_pick best = { 0 };
	unsigned int d, v;

	if (!wd && !wv)
		wd = wv = 1;
	for (v = 0; v < e->nv; v++) {
		for (d = 0; d < e->nd; d++) {
			uint8_t dm, vm, lo, blo;
			uint32_t s;

			if (!eye_row_get(&e->row[v], d))
				continue;
			eye_margins_2d(e, d, v, &dm, &vm);
			s = (uint32_t)dm * wd + (uint32_t)vm * wv;
			lo = dm < vm ? dm : vm;
			blo = best.dm < best.vm ? best.dm : best.vm;
			if (best.found && (s < best.score || (s == best.score && lo <= blo)))
				continue;
			best.found = 1;
			best.d = (uint8_t)d;
			best.v = (uint8_t)v;
			best.dm = dm;
			best.vm = vm;
			best.score = s;
		}
	}
	return best;
}

/* Level 3: a group margin is the minimum over its lanes (one byte each). */
static inline uint8_t eye_group_margin(const uint8_t *m, unsigned int n)
{
	uint8_t g = 0xff;
	unsigned int i;

	for (i = 0; i < n; i++)
		if (m[i] < g)
			g = m[i];
	return n ? g : 0;
}

/*
 * Compact 64-row 2D contour (258 bytes/lane, docsClean/07):
 * invalid or narrow (right - left < 5) rows store sentinel { 127, 0 }.
 */
struct eye_contour {
	struct eye_win row[EYE_MAX_VREF];
	uint8_t nrows;
};

static inline struct eye_win eye_contour_row(const struct eye_row *r, unsigned int n)
{
	struct eye_win w = eye_longest_run(r, n);

	if (w.left > w.right || (w.right - w.left) < 5) {
		w.left = 127;
		w.right = 0;
	}
	return w;
}

static inline void eye_contour_margins(const struct eye_contour *c, int x, int y,
				       uint8_t *dm, uint8_t *vm)
{
	int ymin = y, ymax = y;
	int l, r;

	if (y < 0 || y >= (int)c->nrows || c->row[y].left > c->row[y].right ||
	    x < c->row[y].left || x > c->row[y].right) {
		*dm = 0;
		*vm = 0;
		return;
	}
	l = x - c->row[y].left;
	r = c->row[y].right - x;
	*dm = (uint8_t)(l < r ? l : r);
	while (ymin > 0 && c->row[ymin - 1].left <= c->row[ymin - 1].right &&
	       c->row[ymin - 1].left < x && x < c->row[ymin - 1].right)
		ymin--;
	while (ymax + 1 < (int)c->nrows && c->row[ymax + 1].left <= c->row[ymax + 1].right &&
	       c->row[ymax + 1].left < x && x < c->row[ymax + 1].right)
		ymax++;
	l = y - ymin;
	r = ymax - y;
	*vm = (uint8_t)(l < r ? l : r);
}

/* Inscribed-diamond margin optimizer (Train2DMisc[10] == 0). */
static inline struct eye_pick eye_contour_pick_diamond(const struct eye_contour *c,
						       uint8_t wd, uint8_t wv)
{
	struct eye_pick best = { 0 };
	unsigned int y;

	if (!wd && !wv)
		wd = wv = 1;
	for (y = 0; y < c->nrows && y < EYE_MAX_VREF; y++) {
		int lo = c->row[y].left, hi = c->row[y].right, x;

		if (lo > hi)
			continue;
		for (x = lo; x <= hi; x++) {
			uint8_t dm, vm, mlo, blo;
			uint32_t s;

			eye_contour_margins(c, x, (int)y, &dm, &vm);
			s = (uint32_t)dm * wd + (uint32_t)vm * wv;
			mlo = dm < vm ? dm : vm;
			blo = best.dm < best.vm ? best.dm : best.vm;
			if (best.found && (s < best.score || (s == best.score && mlo <= blo)))
				continue;
			best.found = 1;
			best.d = (uint8_t)x;
			best.v = (uint8_t)y;
			best.dm = dm;
			best.vm = vm;
			best.score = s;
		}
	}
	return best;
}

/* Weighted centroid optimizer (Train2DMisc[10] == 1). */
static inline struct eye_pick eye_contour_pick_centroid(const struct eye_contour *c,
							uint16_t train2d_misc)
{
	struct eye_pick res = { 0 };
	uint32_t sum_n = 0, sum_nx = 0, sum_w = 0, sum_wy = 0;
	unsigned int mode = (train2d_misc >> 11) & 3u;
	unsigned int y;

	for (y = 0; y < c->nrows && y < EYE_MAX_VREF; y++) {
		int lo = c->row[y].left, hi = c->row[y].right;
		uint32_t n, w;

		if (lo > hi)
			continue;
		n = (uint32_t)(hi - lo + 1);
		if (mode == 0) {
			w = n;
		} else if (mode == 1) {
			w = n * n;
		} else {
			uint32_t tmp = n;

			w = 0;
			while (tmp > 1 && w < 7) {
				tmp >>= 1;
				w++;
			}
		}
		sum_n += n;
		sum_nx += n * (uint32_t)(lo + hi);
		sum_w += w;
		sum_wy += w * y;
	}
	if (!sum_n || !sum_w)
		return res;
	res.found = 1;
	res.d = (uint8_t)(((sum_nx / sum_n) + 1u) >> 1);
	res.v = (uint8_t)((((2u * sum_wy) / sum_w) + 1u) >> 1);
	eye_contour_margins(c, res.d, res.v, &res.dm, &res.vm);
	res.score = (uint32_t)res.dm + res.vm;
	return res;
}

static inline struct eye_pick eye_contour_pick(const struct eye_contour *c,
					       uint16_t train2d_misc,
					       uint8_t wd, uint8_t wv)
{
	if (train2d_misc & 0x0400u)
		return eye_contour_pick_centroid(c, train2d_misc);
	return eye_contour_pick_diamond(c, wd, wv);
}

/* 1D RDC at 6400 MT/s, docsClean 417841d: bit 7 is reserved. */
static inline uint16_t rdc_pack_delay(unsigned int linear)
{
	return (uint16_t)(((linear >> 7) << 8) | (linear & 0x7fu));
}

/* AL1, normal 128-point RDC window. Negative means invalid calibration. */
static inline int rdc_linear_start(unsigned int k, unsigned int dk, unsigned int d5)
{
	if (!d5 || (k < 5 && dk > k * d5))
		return -1;
	if (k >= 5)
		return 0; /* correction >= 320, so start clamps to zero */
	int center = 0x120 - (int)(((d5 * k - dk) * 64u) / d5);

	return center > 64 ? center - 64 : 0;
}

static inline uint16_t eye_pack_rx_vref(int vref_seed, int y_opt)
{
	int raw = vref_seed + y_opt;

	if (raw < 0)
		raw = 0;
	if (raw > 0x1ff)
		raw = 0x1ff;
	return (uint16_t)(((raw >> 6) << 7) | (raw & 0x3f));
}

static inline void eye_min_u8(uint8_t *acc, uint8_t val)
{
	if (val < *acc)
		*acc = val;
}

#endif
