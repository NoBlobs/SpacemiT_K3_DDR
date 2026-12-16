/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Copyright (C) 2026 Thalles Campagnani */
/**
 * Training engine: candidate evaluation and eye construction, after the
 * three-level model of ``docsClean/07`` ("Concrete three-level eye acceptance
 * model", a recommended design, not recovered reference behaviour):
 *
 * - level 1: one point (delay, VREF): N transfers, PASS only with zero errors;
 * - level 2: the longest contiguous PASS window on the delay axis and its
 *   centre, or the 2D point with the best weighted margin;
 * - level 3: margins ``min(c - L, R - c)`` and their minimum over a group.
 *
 * Pure code on an explicit context: no MMIO, no global state; a stage
 * supplies the transfer-and-compare callback. Scan boundaries count as
 * failing coordinates just outside the scan (our policy; ``docsClean/07``
 * leaves truncated eyes open), so a margin is never larger than what was
 * observed. Also the 64-row 2D contour of ``docsClean/07`` with its two
 * optimizers, and the 1D RDC and receiver-VREF packing helpers.
 */
/**/
#ifndef TRAIN_EYE_H
#define TRAIN_EYE_H

#include <stdint.h>

/** Most samples on the delay axis. */
#define EYE_MAX_DELAY	128
/** Most samples on the voltage axis. */
#define EYE_MAX_VREF	64

/** One delay scan: bit ``i`` set when sample ``i`` passed. */
struct eye_row {
	/** The sample bits, 32 per word. */
	uint32_t w[EYE_MAX_DELAY / 32];
};

/** Inclusive sample window; ``left > right`` means no passing sample. */
struct eye_win {
	/** First and last passing sample. */
	int16_t left, right;
};

/** A scan axis: sample ``i`` is the coordinate ``lo + i * step``, ``i < n``. */
struct eye_axis {
	/** Coordinate of sample 0. */
	uint16_t lo;
	/** Coordinate step between samples. */
	uint8_t step;
	/** Number of samples. */
	uint8_t n;
};

/**
 * Callback: one transfer of the training pattern at (delay, VREF), both in
 * axis coordinates.
 *
 * Returns the number of bit errors, or a negative value to abort the scan
 * (hardware error).
 */
typedef int (*eye_eval_fn)(void *ctx, unsigned int delay, unsigned int vref);

/**
 * Coordinate of a sample.
 *
 * Args:
 *     a: The axis.
 *     i: Sample index.
 *
 * Returns:
 *     ``a->lo + i * a->step``.
 */
static inline uint16_t eye_coord(const struct eye_axis *a, unsigned int i)
{
	return (uint16_t)(a->lo + i * a->step);
}

/**
 * Transfers per point: ``base * 2^BitTimeControl[2:0]``.
 *
 * Args:
 *     base: Base number of transfers.
 *     bit_time_control: ``BitTimeControl``.
 *
 * Returns:
 *     The number of transfers.
 */
static inline uint32_t eye_samples(uint32_t base, uint8_t bit_time_control)
{
	return base << (bit_time_control & 0x7);
}

/**
 * Mark every sample of a row as failing.
 *
 * Args:
 *     r: The row.
 */
static inline void eye_row_clear(struct eye_row *r)
{
	unsigned int i;

	for (i = 0; i < EYE_MAX_DELAY / 32; i++)
		r->w[i] = 0;
}

/**
 * Mark a sample as passing (ignored beyond ``EYE_MAX_DELAY``).
 *
 * Args:
 *     r: The row.
 *     i: Sample index.
 */
static inline void eye_row_set(struct eye_row *r, unsigned int i)
{
	if (i < EYE_MAX_DELAY)
		r->w[i >> 5] |= 1u << (i & 31);
}

/**
 * Whether a sample passed.
 *
 * Args:
 *     r: The row.
 *     i: Sample index.
 *
 * Returns:
 *     1 if it passed, 0 otherwise (and beyond ``EYE_MAX_DELAY``).
 */
static inline int eye_row_get(const struct eye_row *r, unsigned int i)
{
	return i < EYE_MAX_DELAY && ((r->w[i >> 5] >> (i & 31)) & 1u);
}

/**
 * Level 1: evaluate one point with ``n`` transfers, stopping at the first
 * error.
 *
 * Args:
 *     fn: Transfer callback.
 *     ctx: Callback context.
 *     delay: Delay coordinate.
 *     vref: VREF coordinate.
 *     n: Number of transfers.
 *
 * Returns:
 *     1 PASS (no error), 0 FAIL, -1 abort.
 */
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

/**
 * Scan the delay axis at one VREF.
 *
 * Args:
 *     fn: Transfer callback.
 *     ctx: Callback context.
 *     a: Delay axis.
 *     vref: VREF coordinate.
 *     n: Transfers per point.
 *     row: Receives the result.
 *
 * Returns:
 *     The number of PASS samples, or -1 on abort.
 */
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

/**
 * Width of a window in samples.
 *
 * Args:
 *     w: The window.
 *
 * Returns:
 *     ``right - left + 1``, 0 for an empty window.
 */
static inline int eye_win_width(struct eye_win w)
{
	return w.left > w.right ? 0 : w.right - w.left + 1;
}

/**
 * Level 2: the longest contiguous PASS run among samples ``0..n-1`` (the
 * first one on a tie). Shorter runs, isolated noise islands included, are
 * ignored.
 *
 * Args:
 *     r: The row.
 *     n: Number of samples (at most ``EYE_MAX_DELAY``).
 *
 * Returns:
 *     The window, empty if no sample passed.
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

/**
 * Midpoint sample of a window, rounded down.
 *
 * Args:
 *     w: The window.
 *
 * Returns:
 *     ``(left + right) / 2``.
 */
static inline int eye_win_center(struct eye_win w)
{
	return (w.left + w.right) / 2;
}

/**
 * Margin of a sample inside a window: the distance to the nearest failing
 * sample (``left - 1`` or ``right + 1``).
 *
 * Args:
 *     c: Sample.
 *     w: The window.
 *
 * Returns:
 *     The margin in samples, 0 if ``c`` is outside ``w``.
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

/**
 * Level 2 acceptance of a 1D window.
 *
 * Args:
 *     w: The window.
 *     w_min: Minimum width.
 *
 * Returns:
 *     Non-zero when the window is non-empty and at least ``w_min`` wide.
 */
static inline int eye_win_ok(struct eye_win w, unsigned int w_min)
{
	return eye_win_width(w) >= (int)w_min && eye_win_width(w) > 0;
}

/** A 2D scan: ``row[v]`` is the delay scan at voltage sample ``v``. */
struct eye_2d {
	/** The delay scans. */
	struct eye_row row[EYE_MAX_VREF];
	/** Number of delay and voltage samples. */
	uint8_t nd, nv;
};

/** The point an optimizer chose. */
struct eye_pick {
	/** Non-zero when a point was found. */
	uint8_t found;
	/** Selected delay and voltage sample indices. */
	uint8_t d, v;
	/** Delay and voltage margins, in samples. */
	uint8_t dm, vm;
	/** Weighted score of the point. */
	uint32_t score;
};

/**
 * Scan ``nv`` voltages by ``nd`` delays.
 *
 * Args:
 *     fn: Transfer callback.
 *     ctx: Callback context.
 *     da: Delay axis.
 *     va: Voltage axis.
 *     n: Transfers per point.
 *     e: Receives the scan.
 *
 * Returns:
 *     The number of PASS points, or -1 on abort.
 */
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

/**
 * Margins of a point: the distance to the nearest FAIL or scan boundary on
 * each axis.
 *
 * Args:
 *     e: The 2D scan.
 *     d: Delay sample.
 *     v: Voltage sample.
 *     dm: Receives the delay margin.
 *     vm: Receives the voltage margin.
 */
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

/**
 * Level 2 in 2D: the PASS point with the highest
 * ``delay_margin * wd + voltage_margin * wv`` (both weights 0 means both 1).
 * Ties: the larger smaller margin, then the lower ``v``, then the lower ``d``.
 *
 * Args:
 *     e: The 2D scan.
 *     wd: Delay weight.
 *     wv: Voltage weight.
 *
 * Returns:
 *     The pick (``found`` 0 if no point passed).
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

/**
 * Level 3: a group margin is the minimum over its lanes.
 *
 * Args:
 *     m: Lane margins.
 *     n: Number of lanes.
 *
 * Returns:
 *     The minimum, 0 for an empty group.
 */
static inline uint8_t eye_group_margin(const uint8_t *m, unsigned int n)
{
	uint8_t g = 0xff;
	unsigned int i;

	for (i = 0; i < n; i++)
		if (m[i] < g)
			g = m[i];
	return n ? g : 0;
}

/**
 * Compact 64-row 2D contour (258 bytes per lane, ``docsClean/07``): one
 * window per VREF row. Invalid or narrow rows (``right - left < 5``) hold the
 * sentinel ``{ 127, 0 }``.
 */
struct eye_contour {
	/** The window of each VREF row. */
	struct eye_win row[EYE_MAX_VREF];
	/** Number of rows. */
	uint8_t nrows;
};

/**
 * Contour row of a delay scan: its longest run, or the sentinel when empty
 * or narrower than 6 samples.
 *
 * Args:
 *     r: The delay scan.
 *     n: Number of samples.
 *
 * Returns:
 *     The row window.
 */
static inline struct eye_win eye_contour_row(const struct eye_row *r, unsigned int n)
{
	struct eye_win w = eye_longest_run(r, n);

	if (w.left > w.right || (w.right - w.left) < 5) {
		w.left = 127;
		w.right = 0;
	}
	return w;
}

/**
 * Margins of a point of a contour: on the delay axis the distance to the
 * row's edges; on the voltage axis the number of neighbouring rows, up and
 * down, whose window strictly contains ``x`` (the smaller of the two).
 *
 * Args:
 *     c: The contour.
 *     x: Delay sample.
 *     y: VREF row.
 *     dm: Receives the delay margin (0 outside the eye).
 *     vm: Receives the voltage margin (0 outside the eye).
 */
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

/**
 * Inscribed-diamond margin optimizer (``Train2DMisc[10] == 0``): the point
 * with the best weighted margin, ties as in :c:func:`eye_pick_2d`.
 *
 * Args:
 *     c: The contour.
 *     wd: Delay weight.
 *     wv: Voltage weight.
 *
 * Returns:
 *     The pick.
 */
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

/**
 * Weighted centroid optimizer (``Train2DMisc[10] == 1``): the delay is the
 * width-weighted mean of the row centres; the VREF row is the weighted mean
 * of the rows, the weight being the width (``Train2DMisc[12:11] = 0``), its
 * square (1) or ``floor(log2(width))`` capped at 7 (2, 3).
 *
 * Args:
 *     c: The contour.
 *     train2d_misc: ``Train2DMisc``.
 *
 * Returns:
 *     The pick, with its margins (``found`` 0 if no valid row).
 */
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

/**
 * Choose the operating point of a contour with the optimizer
 * ``Train2DMisc[10]`` selects.
 *
 * Args:
 *     c: The contour.
 *     train2d_misc: ``Train2DMisc``.
 *     wd: Delay weight (diamond only).
 *     wv: Voltage weight (diamond only).
 *
 * Returns:
 *     The pick.
 */
static inline struct eye_pick eye_contour_pick(const struct eye_contour *c,
					       uint16_t train2d_misc,
					       uint8_t wd, uint8_t wv)
{
	if (train2d_misc & 0x0400u)
		return eye_contour_pick_centroid(c, train2d_misc);
	return eye_contour_pick_diamond(c, wd, wv);
}

/**
 * Pack a linear 1D RDC delay for the CSR at 6400 MT/s (``docsClean``
 * ``417841d``): bit 7 is reserved, so the bits above 6 move up by one.
 *
 * Args:
 *     linear: Linear delay.
 *
 * Returns:
 *     The CSR value.
 */
static inline uint16_t rdc_pack_delay(unsigned int linear)
{
	return (uint16_t)(((linear >> 7) << 8) | (linear & 0x7fu));
}

/**
 * Start of the normal 128-point 1D RDC window (answer AL1), from the
 * DevInit step 3.6 calibration.
 *
 * Args:
 *     k: Selected step ``k`` of step 3.6.
 *     dk: Delay ``d[k]``.
 *     d5: Reference delay ``d5``.
 *
 * Returns:
 *     The first linear delay of the window, or -1 for an invalid
 *     calibration.
 */
static inline int rdc_linear_start(unsigned int k, unsigned int dk, unsigned int d5)
{
	if (!d5 || (k < 5 && dk > k * d5))
		return -1;
	if (k >= 5)
		return 0; /* correction >= 320, so start clamps to zero */
	int center = 0x120 - (int)(((d5 * k - dk) * 64u) / d5);

	return center > 64 ? center - 64 : 0;
}

/**
 * Pack a receiver VREF (seed plus the chosen row), clamped to ``0..0x1ff``,
 * in the CSR layout ``((raw >> 6) << 7) | (raw & 0x3f)``.
 *
 * Args:
 *     vref_seed: VREF the scan started from.
 *     y_opt: Chosen row offset.
 *
 * Returns:
 *     The CSR value.
 */
static inline uint16_t eye_pack_rx_vref(int vref_seed, int y_opt)
{
	int raw = vref_seed + y_opt;

	if (raw < 0)
		raw = 0;
	if (raw > 0x1ff)
		raw = 0x1ff;
	return (uint16_t)(((raw >> 6) << 7) | (raw & 0x3f));
}

/**
 * Keep the minimum of a byte accumulator.
 *
 * Args:
 *     acc: Accumulator.
 *     val: New value.
 */
static inline void eye_min_u8(uint8_t *acc, uint8_t val)
{
	if (val < *acc)
		*acc = val;
}

#endif
