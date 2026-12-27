/* How far each lamp of a night sees, in 1024 directions around it. */
#include <math.h>
#include <string.h>
#ifdef __x86_64__
#include <immintrin.h>
#endif

typedef struct { float x0, y0, x1, y1, thick; } Edge;
typedef struct { float left, top, cell; unsigned across, down; } Grid;
typedef struct { float x, y, reach, size, deep; } Lamp;

/* The directions go around a square: 256 on each of its four sides. Along one side, one divided by the distance to a straight wall grows by the same
   amount from direction to direction. Since slant[k] > 0 is constant per direction, we factor it out of every wall and apply 1/slant[k] once at the end.
   Each side has 8 extra scratch floats (`STRIDE = SIDE + 8`) so short walls can blend one full 8-wide SIMD vector without crossing into the next side. */
enum { SIDE = 256, STRIDE = SIDE + 8, ALL = SIDE * 4, WIDE = 32 };
static float inv_slant[SIDE] __attribute__((aligned(32)));
static float init_side[SIDE] __attribute__((aligned(32)));
static int tables_ready;
static unsigned stamp;

#ifdef __x86_64__
static const int tail_masks[9][8] __attribute__((aligned(32))) = {
	{ 0, 0, 0, 0, 0, 0, 0, 0 },
	{ -1, 0, 0, 0, 0, 0, 0, 0 },
	{ -1, -1, 0, 0, 0, 0, 0, 0 },
	{ -1, -1, -1, 0, 0, 0, 0, 0 },
	{ -1, -1, -1, -1, 0, 0, 0, 0 },
	{ -1, -1, -1, -1, -1, 0, 0, 0 },
	{ -1, -1, -1, -1, -1, -1, 0, 0 },
	{ -1, -1, -1, -1, -1, -1, -1, 0 },
	{ -1, -1, -1, -1, -1, -1, -1, -1 }
};
#endif

static void init_tables(void) {
	if (tables_ready) return;
	for (int k = 0; k < SIDE; k++) {
		float t = ((float)k + 0.5f) * (2.0f / SIDE) - 1.0f;
		float is = sqrtf(1.0f + t * t);
		inv_slant[k] = is;
		init_side[k] = is * (1.0f / 1.9f);
	}
	tables_ready = 1;
}

/* The side in which a point is: 0 right, 1 down, 2 left, 3 up. */
static inline unsigned side_of(float x, float y) {
	unsigned a = x + y > 0, b = x - y > 0;
	return a ? b ^ 1 : 2 + b;
}
static inline int near_it(const Edge *e, float lx, float ly, float reach2) {
	float x0 = e->x0 < e->x1 ? e->x0 : e->x1, x1 = e->x0 < e->x1 ? e->x1 : e->x0;
	float y0 = e->y0 < e->y1 ? e->y0 : e->y1, y1 = e->y0 < e->y1 ? e->y1 : e->y0;
	float x = lx < x0 ? x0 - lx : lx > x1 ? lx - x1 : 0;
	float y = ly < y0 ? y0 - ly : ly > y1 ? ly - y1 : 0;
	return x * x + y * y <= reach2;
}

/* Fallback scalar implementation for non-x86 or non-AVX2 CPUs. */
static void one_wall_any(float *restrict row, const Edge *e, const Lamp *l, float scale, float deep_s2) {
	float ax = (e->x0 - l->x) * scale, ay = (e->y0 - l->y) * scale, bx = (e->x1 - l->x) * scale, by = (e->y1 - l->y) * scale;
	float c = ax * by - ay * bx, nx, ny;
	unsigned side, many;
	if (fabsf(c) < 1e-9f) return;
	if (c < 0) {
		float x = ax, y = ay;
		ax = bx; ay = by; bx = x; by = y;
		c = -c;
		if (e->thick != 0) c += deep_s2 * e->thick;
	}
	nx = by - ay;
	ny = ax - bx;
	c = 1.0f / c;
	side = side_of(ax, ay);
	many = (side_of(bx, by) - side) & 3;
	for (unsigned i = 0; i <= many; i++, side = (side + 1) & 3) {
		float px = side == 0 ? nx : side == 1 ? ny : side == 2 ? -nx : -ny;
		float py = side == 0 ? ny : side == 1 ? -nx : side == 2 ? -ny : nx;
		float t0 = i ? -1.0f : (side & 1 ? -ax / ay : ay / ax);
		float t1 = i < many ? 1.0f : (side & 1 ? -bx / by : by / bx);
		float step = py * c * (2.0f / SIDE), from = (px + py * (1.0f / SIDE - 1.0f)) * c;
		float *restrict to = row + side * STRIDE;
		int k0, k1;
		if (!(t0 >= -1.0f)) t0 = -1.0f;
		if (!(t1 <= 1.0f)) t1 = 1.0f;
		if (t1 <= t0) continue;
		k0 = (int)((t0 + 1.0f) * (SIDE / 2) + 0.5f);
		k1 = (int)((t1 + 1.0f) * (SIDE / 2) + 0.5f);
		if (k1 <= k0) { k0 = (int)((t0 + t1 + 2.0f) * (SIDE / 4)); k1 = k0 + 1; }
		if (k1 > SIDE) k1 = SIDE;
		for (int k = k0; k < k1; k++) {
			float d = from + step * (float)k;
			to[k] = d > to[k] ? d : to[k];
		}
	}
}

static unsigned lamp_row_any(const Lamp *l, const Edge *walls, unsigned long nw, const Grid *g, const unsigned *starts, unsigned long ns, const unsigned *list, unsigned long nl, unsigned *seen, unsigned long nn, const Edge *moving, unsigned long nm, unsigned short *restrict out) {
	float srow[4 * STRIDE], row[ALL], low[ALL + WIDE * 4], high[ALL + WIDE * 4];
	float first = 2.0f, scale = 1.0f / l->reach, deep_s2 = l->deep * scale * scale, lx = l->x, ly = l->y, reach2 = l->reach * l->reach;
	unsigned found = 0;
	int wide = 2;
	for (int s = 0; s < 4; s++) memcpy(srow + s * STRIDE, init_side, sizeof init_side);
	if (nw && g->across && ns > (unsigned long)g->across * g->down) {
		float inv_cell = 1.0f / g->cell;
		float x0 = floorf((lx - l->reach - g->left) * inv_cell), x1 = floorf((lx + l->reach - g->left) * inv_cell);
		float y0 = floorf((ly - l->reach - g->top) * inv_cell), y1 = floorf((ly + l->reach - g->top) * inv_cell);
		if (x0 < 0) x0 = 0;
		if (y0 < 0) y0 = 0;
		if (x1 > (float)(g->across - 1)) x1 = (float)(g->across - 1);
		if (y1 > (float)(g->down - 1)) y1 = (float)(g->down - 1);
		if (++stamp == 0) { memset(seen, 0, nn * sizeof *seen); stamp = 1; }
		if (x1 >= x0) for (int y = (int)y0; y <= (int)y1; y++) {
			unsigned at = starts[(unsigned)y * g->across + (unsigned)x0], end = starts[(unsigned)y * g->across + (unsigned)x1 + 1];
			if (end > nl) end = (unsigned)nl;
			for (; at < end; at++) {
				unsigned i = list[at];
				if (i >= nw || i >= nn || seen[i] == stamp) continue;
				seen[i] = stamp;
				if (near_it(walls + i, lx, ly, reach2)) { one_wall_any(srow, walls + i, l, scale, deep_s2); found++; }
			}
		}
	}
	for (unsigned long i = 0; i < nm; i++) if (near_it(moving + i, lx, ly, reach2)) { one_wall_any(srow, moving + i, l, scale, deep_s2); found++; }
	if (!found) {
		unsigned short v = (unsigned short)(1.9f * 32767.0f), vp = (unsigned short)(1.9f * 32767.0f + 1.0f);
		unsigned long long pack = (unsigned long long)v | ((unsigned long long)v << 16) | ((unsigned long long)vp << 32) | ((unsigned long long)2 << 48);
		unsigned long long *o64 = (unsigned long long *)out;
		for (int k = 0; k < ALL; k++) o64[k] = pack;
		return 0;
	}
	for (int s = 0; s < 4; s++) {
		const float *sr = srow + s * STRIDE;
		float *r = row + s * SIDE;
		for (int k = 0; k < SIDE; k++) {
			float d = inv_slant[k] / sr[k];
			r[k] = d;
			first = d < first ? d : first;
		}
	}
	if (first < 1.0f) {
		float w = l->size * scale / (first > 0.004f ? first : 0.004f) * SIDE + 2.0f;
		while (wide < WIDE && (float)wide < w) wide *= 2;
	}
	memcpy(low + WIDE, row, sizeof row);
	memcpy(low, row + ALL - WIDE, WIDE * sizeof(float));
	memcpy(low + WIDE + ALL, row, WIDE * 3 * sizeof(float));
	memcpy(high, low, sizeof low);
	int lo = WIDE - wide, hi = WIDE + ALL + wide;
	for (int s = 1; s < wide; s *= 2) for (int k = lo; k < hi; k++) {
		low[k] = low[k + s] < low[k] ? low[k + s] : low[k];
		high[k] = high[k + s] > high[k] ? high[k + s] : high[k];
	}
	for (int k = 0; k < ALL; k++) {
		const float *a = low + WIDE + k, *b = high + WIDE + k;
		float n = a[-wide] < a[1] ? a[-wide] : a[1], f = b[-wide] > b[1] ? b[-wide] : b[1];
		n = row[k] < n ? row[k] : n;
		f = row[k] > f ? row[k] : f;
		out[k * 4] = (unsigned short)(row[k] * 32767.0f);
		out[k * 4 + 1] = (unsigned short)(n * 32767.0f);
		out[k * 4 + 2] = (unsigned short)(f * 32767.0f + 1.0f);
		out[k * 4 + 3] = (unsigned short)wide;
	}
	return found;
}

#ifdef __x86_64__
#ifdef __clang__
#pragma clang attribute push(__attribute__((target("avx2,fma"))), apply_to = function)
#else
#pragma GCC push_options
#pragma GCC target("avx2,fma")
#endif

static inline void span_wide(float *restrict to, float from, float step, float t0, float t1) {
	int k0, k1, len;
	if (!(t0 >= -1.0f)) t0 = -1.0f;
	if (!(t1 <= 1.0f)) t1 = 1.0f;
	if (t1 <= t0) return;
	k0 = (int)((t0 + 1.0f) * (SIDE / 2) + 0.5f);
	k1 = (int)((t1 + 1.0f) * (SIDE / 2) + 0.5f);
	if (k1 <= k0) { k0 = (int)((t0 + t1 + 2.0f) * (SIDE / 4)); k1 = k0 + 1; }
	if (k1 > SIDE) k1 = SIDE;
	len = k1 - k0;
	const __m256 ramp = _mm256_setr_ps(0.0f, 1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f, 7.0f);
	__m256 vstep = _mm256_set1_ps(step);
	__m256 vfrom = _mm256_set1_ps(from);
	if (len <= 8) {
		__m256 vd = _mm256_fmadd_ps(vstep, _mm256_add_ps(_mm256_set1_ps((float)k0), ramp), vfrom);
		__m256 cur = _mm256_loadu_ps(to + k0);
		__m256 mask = _mm256_castsi256_ps(_mm256_load_si256((const __m256i *)tail_masks[len]));
		_mm256_storeu_ps(to + k0, _mm256_blendv_ps(cur, _mm256_max_ps(cur, vd), mask));
		return;
	}
	__m256 vstep8 = _mm256_set1_ps(step * 8.0f);
	__m256 vd = _mm256_fmadd_ps(vstep, _mm256_add_ps(_mm256_set1_ps((float)k0), ramp), vfrom);
	int k = k0;
	for (; k + 8 < k1; k += 8) {
		__m256 cur = _mm256_loadu_ps(to + k);
		_mm256_storeu_ps(to + k, _mm256_max_ps(cur, vd));
		vd = _mm256_add_ps(vd, vstep8);
	}
	/* Overlap the last 8 lanes: `max` is idempotent, so there is no scalar tail loop. */
	int last = k1 - 8;
	__m256 vlast = _mm256_fmadd_ps(vstep, _mm256_add_ps(_mm256_set1_ps((float)last), ramp), vfrom);
	__m256 cur = _mm256_loadu_ps(to + last);
	_mm256_storeu_ps(to + last, _mm256_max_ps(cur, vlast));
}

static inline void one_wall_wide(float *restrict row, const Edge *e, float lx, float ly, float scale, float deep_s2) {
	float x0 = e->x0 - lx, y0 = e->y0 - ly, x1 = e->x1 - lx, y1 = e->y1 - ly;
	float ax = x0 * scale, ay = y0 * scale, bx = x1 * scale, by = y1 * scale;
	float c = ax * by - ay * bx;
	float ac = fabsf(c);
	if (__builtin_expect(ac < 1e-9f, 0)) return;
	/* Branchless clockwise swap: front and back walls occur 50/50, so a branch mispredicts on half of all walls. */
	int neg = c < 0.0f;
	float fx = neg ? bx : ax, fy = neg ? by : ay;
	float gx = neg ? ax : bx, gy = neg ? ay : by;
	float cc = neg ? (ac + deep_s2 * e->thick) : ac;
	float nx = gy - fy, ny = fx - gx;
	unsigned sa = side_of(fx, fy), sb = side_of(gx, gy);
	/* Compute 1/cc, t_start and t_end simultaneously with a single 4-wide SIMD division. */
	float na = (sa & 1) ? -fx : fy, da = (sa & 1) ? fy : fx;
	float nb = (sb & 1) ? -gx : gy, db = (sb & 1) ? gy : gx;
	__m128 q = _mm_div_ps(_mm_setr_ps(1.0f, na, nb, 1.0f), _mm_setr_ps(cc, da, db, 1.0f));
	float inv_c = _mm_cvtss_f32(q);
	float ta = _mm_cvtss_f32(_mm_shuffle_ps(q, q, 1));
	float tb = _mm_cvtss_f32(_mm_shuffle_ps(q, q, 2));
	if (__builtin_expect(sa == sb, 1)) {
		float px = (sa & 1) ? ny : nx, py = (sa & 1) ? -nx : ny;
		if (sa & 2) { px = -px; py = -py; }
		span_wide(row + sa * STRIDE, (px + py * (1.0f / SIDE - 1.0f)) * inv_c, py * inv_c * (2.0f / SIDE), ta, tb);
		return;
	}
	unsigned many = (sb - sa) & 3, side = sa;
	for (unsigned i = 0; i <= many; i++, side = (side + 1) & 3) {
		float px = (side & 1) ? ny : nx, py = (side & 1) ? -nx : ny;
		if (side & 2) { px = -px; py = -py; }
		span_wide(row + side * STRIDE, (px + py * (1.0f / SIDE - 1.0f)) * inv_c, py * inv_c * (2.0f / SIDE), i ? -1.0f : ta, i < many ? 1.0f : tb);
	}
}

static inline void span_k_wide(float *restrict to, float from, float step, int k0, int k1) {
	int len = k1 - k0;
	const __m256 ramp = _mm256_setr_ps(0.0f, 1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f, 7.0f);
	__m256 vstep = _mm256_set1_ps(step);
	__m256 vfrom = _mm256_set1_ps(from);
	if (len <= 8) {
		__m256 vd = _mm256_fmadd_ps(vstep, _mm256_add_ps(_mm256_set1_ps((float)k0), ramp), vfrom);
		__m256 cur = _mm256_loadu_ps(to + k0);
		__m256 mask = _mm256_castsi256_ps(_mm256_load_si256((const __m256i *)tail_masks[len]));
		_mm256_storeu_ps(to + k0, _mm256_blendv_ps(cur, _mm256_max_ps(cur, vd), mask));
		return;
	}
	__m256 vstep8 = _mm256_set1_ps(step * 8.0f);
	__m256 vd = _mm256_fmadd_ps(vstep, _mm256_add_ps(_mm256_set1_ps((float)k0), ramp), vfrom);
	int k = k0;
	for (; k + 8 < k1; k += 8) {
		__m256 cur = _mm256_loadu_ps(to + k);
		_mm256_storeu_ps(to + k, _mm256_max_ps(cur, vd));
		vd = _mm256_add_ps(vd, vstep8);
	}
	int last = k1 - 8;
	__m256 vlast = _mm256_fmadd_ps(vstep, _mm256_add_ps(_mm256_set1_ps((float)last), ramp), vfrom);
	__m256 cur = _mm256_loadu_ps(to + last);
	_mm256_storeu_ps(to + last, _mm256_max_ps(cur, vlast));
}

/* Process 8 candidate edges in parallel: distance test, clockwise orientation, side classification, and all 24 divisions in AVX2. */
static unsigned flush_walls_wide(float *restrict srow, const Edge *const *batch, float lx, float ly, float reach2, float scale, float deep_s2) {
	__m256 x0 = _mm256_setr_ps(batch[0]->x0, batch[1]->x0, batch[2]->x0, batch[3]->x0, batch[4]->x0, batch[5]->x0, batch[6]->x0, batch[7]->x0);
	__m256 y0 = _mm256_setr_ps(batch[0]->y0, batch[1]->y0, batch[2]->y0, batch[3]->y0, batch[4]->y0, batch[5]->y0, batch[6]->y0, batch[7]->y0);
	__m256 x1 = _mm256_setr_ps(batch[0]->x1, batch[1]->x1, batch[2]->x1, batch[3]->x1, batch[4]->x1, batch[5]->x1, batch[6]->x1, batch[7]->x1);
	__m256 y1 = _mm256_setr_ps(batch[0]->y1, batch[1]->y1, batch[2]->y1, batch[3]->y1, batch[4]->y1, batch[5]->y1, batch[6]->y1, batch[7]->y1);
	__m256 vlx = _mm256_set1_ps(lx), vly = _mm256_set1_ps(ly), zero = _mm256_setzero_ps();
	__m256 dx0 = _mm256_sub_ps(x0, vlx), dy0 = _mm256_sub_ps(y0, vly);
	__m256 dx1 = _mm256_sub_ps(x1, vlx), dy1 = _mm256_sub_ps(y1, vly);
	/* Nearest point of each edge's AABB to the lamp (at origin in shifted coords). */
	__m256 minx = _mm256_min_ps(dx0, dx1), maxx = _mm256_max_ps(dx0, dx1);
	__m256 miny = _mm256_min_ps(dy0, dy1), maxy = _mm256_max_ps(dy0, dy1);
	__m256 cx = _mm256_max_ps(_mm256_max_ps(minx, _mm256_sub_ps(zero, maxx)), zero);
	__m256 cy = _mm256_max_ps(_mm256_max_ps(miny, _mm256_sub_ps(zero, maxy)), zero);
	__m256 d2 = _mm256_fmadd_ps(cx, cx, _mm256_mul_ps(cy, cy));
	int near_mask = _mm256_movemask_ps(_mm256_cmp_ps(d2, _mm256_set1_ps(reach2), _CMP_LE_OQ));
	if (!near_mask) return 0;
	unsigned found = (unsigned)__builtin_popcount((unsigned)near_mask);
	__m256 vscale = _mm256_set1_ps(scale);
	__m256 ax = _mm256_mul_ps(dx0, vscale), ay = _mm256_mul_ps(dy0, vscale);
	__m256 bx = _mm256_mul_ps(dx1, vscale), by = _mm256_mul_ps(dy1, vscale);
	__m256 c = _mm256_fmsub_ps(ax, by, _mm256_mul_ps(ay, bx));
	__m256 sign_bit = _mm256_set1_ps(-0.0f);
	__m256 ac = _mm256_andnot_ps(sign_bit, c);
	int valid_mask = near_mask & _mm256_movemask_ps(_mm256_cmp_ps(ac, _mm256_set1_ps(1e-9f), _CMP_GE_OQ));
	if (!valid_mask) return found;
	__m256 thick = _mm256_setr_ps(batch[0]->thick, batch[1]->thick, batch[2]->thick, batch[3]->thick, batch[4]->thick, batch[5]->thick, batch[6]->thick, batch[7]->thick);
	__m256 neg = _mm256_cmp_ps(c, zero, _CMP_LT_OQ);
	__m256 fx = _mm256_blendv_ps(ax, bx, neg), fy = _mm256_blendv_ps(ay, by, neg);
	__m256 gx = _mm256_blendv_ps(bx, ax, neg), gy = _mm256_blendv_ps(by, ay, neg);
	__m256 cc = _mm256_blendv_ps(ac, _mm256_fmadd_ps(_mm256_set1_ps(deep_s2), thick, ac), neg);
	__m256 nx = _mm256_sub_ps(gy, fy), ny = _mm256_sub_ps(fx, gx);
	/* Side classification for all 8 endpoints: a = (x + y > 0), b = (x - y > 0), side = a ? (b ^ 1) : (2 + b). */
	__m256i one_i = _mm256_set1_epi32(1), two_i = _mm256_set1_epi32(2);
	__m256i aa = _mm256_and_si256(_mm256_castps_si256(_mm256_cmp_ps(_mm256_add_ps(fx, fy), zero, _CMP_GT_OQ)), one_i);
	__m256i ba = _mm256_and_si256(_mm256_castps_si256(_mm256_cmp_ps(_mm256_sub_ps(fx, fy), zero, _CMP_GT_OQ)), one_i);
	__m256i sa = _mm256_blendv_epi8(_mm256_add_epi32(two_i, ba), _mm256_xor_si256(ba, one_i), _mm256_sub_epi32(_mm256_setzero_si256(), aa));
	__m256i ab = _mm256_and_si256(_mm256_castps_si256(_mm256_cmp_ps(_mm256_add_ps(gx, gy), zero, _CMP_GT_OQ)), one_i);
	__m256i bb = _mm256_and_si256(_mm256_castps_si256(_mm256_cmp_ps(_mm256_sub_ps(gx, gy), zero, _CMP_GT_OQ)), one_i);
	__m256i sb = _mm256_blendv_epi8(_mm256_add_epi32(two_i, bb), _mm256_xor_si256(bb, one_i), _mm256_sub_epi32(_mm256_setzero_si256(), ab));
	/* Compute inv_c, ta, tb for all 8 walls in 3 exact AVX2 divides. */
	__m256 odd_a = _mm256_castsi256_ps(_mm256_slli_epi32(sa, 31));
	__m256 odd_b = _mm256_castsi256_ps(_mm256_slli_epi32(sb, 31));
	__m256 na = _mm256_blendv_ps(fy, _mm256_xor_ps(fx, sign_bit), odd_a), da = _mm256_blendv_ps(fx, fy, odd_a);
	__m256 nb = _mm256_blendv_ps(gy, _mm256_xor_ps(gx, sign_bit), odd_b), db = _mm256_blendv_ps(gx, gy, odd_b);
	__m256 inv_c = _mm256_div_ps(_mm256_set1_ps(1.0f), cc);
	__m256 ta = _mm256_div_ps(na, da), tb = _mm256_div_ps(nb, db);
	int same_mask = valid_mask & _mm256_movemask_ps(_mm256_castsi256_ps(_mm256_cmpeq_epi32(sa, sb)));
	int multi_mask = valid_mask & ~same_mask;
	if (same_mask) {
		/* All same-side walls: compute px, py, from, step, k0, k1 for all 8 lanes in parallel. */
		__m256 flip = _mm256_castsi256_ps(_mm256_slli_epi32(sa, 30));
		__m256 px = _mm256_xor_ps(_mm256_blendv_ps(nx, ny, odd_a), _mm256_and_ps(flip, sign_bit));
		__m256 py = _mm256_xor_ps(_mm256_blendv_ps(ny, _mm256_xor_ps(nx, sign_bit), odd_a), _mm256_and_ps(flip, sign_bit));
		__m256 vfrom = _mm256_mul_ps(_mm256_fmadd_ps(py, _mm256_set1_ps(1.0f / SIDE - 1.0f), px), inv_c);
		__m256 vstep = _mm256_mul_ps(_mm256_mul_ps(py, inv_c), _mm256_set1_ps(2.0f / SIDE));
		__m256 m1 = _mm256_set1_ps(-1.0f), p1 = _mm256_set1_ps(1.0f), half = _mm256_set1_ps(0.5f), hside = _mm256_set1_ps(SIDE / 2);
		__m256 t0 = _mm256_blendv_ps(m1, ta, _mm256_cmp_ps(ta, m1, _CMP_GE_OQ));
		__m256 t1 = _mm256_blendv_ps(p1, tb, _mm256_cmp_ps(tb, p1, _CMP_LE_OQ));
		same_mask &= _mm256_movemask_ps(_mm256_cmp_ps(t1, t0, _CMP_GT_OQ));
		if (same_mask) {
			__m256i vk0 = _mm256_cvttps_epi32(_mm256_fmadd_ps(_mm256_add_ps(t0, p1), hside, half));
			__m256i vk1 = _mm256_cvttps_epi32(_mm256_fmadd_ps(_mm256_add_ps(t1, p1), hside, half));
			__m256i thin = _mm256_cmpgt_epi32(vk0, _mm256_sub_epi32(vk1, one_i));
			__m256i mid = _mm256_cvttps_epi32(_mm256_mul_ps(_mm256_add_ps(_mm256_add_ps(t0, t1), _mm256_set1_ps(2.0f)), _mm256_set1_ps(SIDE / 4)));
			vk0 = _mm256_blendv_epi8(vk0, mid, thin);
			vk1 = _mm256_blendv_epi8(vk1, _mm256_add_epi32(mid, one_i), thin);
			vk1 = _mm256_min_epi32(vk1, _mm256_set1_epi32(SIDE));
			int a_sa[8], a_k0[8], a_k1[8];
			float a_from[8], a_step[8];
			_mm256_storeu_si256((__m256i *)a_sa, sa);
			_mm256_storeu_si256((__m256i *)a_k0, vk0);
			_mm256_storeu_si256((__m256i *)a_k1, vk1);
			_mm256_storeu_ps(a_from, vfrom);
			_mm256_storeu_ps(a_step, vstep);
			while (same_mask) {
				int j = __builtin_ctz((unsigned)same_mask);
				same_mask &= same_mask - 1;
				span_k_wide(srow + (unsigned)a_sa[j] * STRIDE, a_from[j], a_step[j], a_k0[j], a_k1[j]);
			}
		}
	}
	if (__builtin_expect(multi_mask != 0, 0)) {
		int a_sa[8], a_sb[8];
		float a_nx[8], a_ny[8], a_ic[8], a_ta[8], a_tb[8];
		_mm256_storeu_si256((__m256i *)a_sa, sa);
		_mm256_storeu_si256((__m256i *)a_sb, sb);
		_mm256_storeu_ps(a_nx, nx);
		_mm256_storeu_ps(a_ny, ny);
		_mm256_storeu_ps(a_ic, inv_c);
		_mm256_storeu_ps(a_ta, ta);
		_mm256_storeu_ps(a_tb, tb);
		while (multi_mask) {
			int j = __builtin_ctz((unsigned)multi_mask);
			multi_mask &= multi_mask - 1;
			unsigned side = (unsigned)a_sa[j], many = ((unsigned)a_sb[j] - side) & 3;
			float lnx = a_nx[j], lny = a_ny[j], lic = a_ic[j];
			for (unsigned i = 0; i <= many; i++, side = (side + 1) & 3) {
				float px = (side & 1) ? lny : lnx, py = (side & 1) ? -lnx : lny;
				if (side & 2) { px = -px; py = -py; }
				span_wide(srow + side * STRIDE, (px + py * (1.0f / SIDE - 1.0f)) * lic, py * lic * (2.0f / SIDE), i ? -1.0f : a_ta[j], i < many ? 1.0f : a_tb[j]);
			}
		}
	}
	return found;
}

static unsigned lamp_row_wide(const Lamp *l, const Edge *walls, unsigned long nw, const Grid *g, const unsigned *starts, unsigned long ns, const unsigned *list, unsigned long nl, unsigned *seen, unsigned long nn, const Edge *moving, unsigned long nm, unsigned short *restrict out) {
	float srow[4 * STRIDE] __attribute__((aligned(32)));
	float row[ALL] __attribute__((aligned(32)));
	float low[ALL + WIDE * 4] __attribute__((aligned(32)));
	float high[ALL + WIDE * 4] __attribute__((aligned(32)));
	const Edge *batch[8];
	int nb = 0;
	float first = 2.0f, scale = 1.0f / l->reach, deep_s2 = l->deep * scale * scale, lx = l->x, ly = l->y, reach2 = l->reach * l->reach;
	unsigned found = 0;
	int wide = 2;
	for (int s = 0; s < 4; s++) memcpy(srow + s * STRIDE, init_side, sizeof init_side);
	if (nw && g->across && ns > (unsigned long)g->across * g->down) {
		float inv_cell = 1.0f / g->cell;
		float x0 = floorf((lx - l->reach - g->left) * inv_cell), x1 = floorf((lx + l->reach - g->left) * inv_cell);
		float y0 = floorf((ly - l->reach - g->top) * inv_cell), y1 = floorf((ly + l->reach - g->top) * inv_cell);
		if (x0 < 0) x0 = 0;
		if (y0 < 0) y0 = 0;
		if (x1 > (float)(g->across - 1)) x1 = (float)(g->across - 1);
		if (y1 > (float)(g->down - 1)) y1 = (float)(g->down - 1);
		if (nw <= 16384) {
			unsigned long long sbits[256];
			memset(sbits, 0, ((nw + 63) >> 6) * sizeof *sbits);
			if (x1 >= x0) for (int y = (int)y0; y <= (int)y1; y++) {
				unsigned at = starts[(unsigned)y * g->across + (unsigned)x0], end = starts[(unsigned)y * g->across + (unsigned)x1 + 1];
				if (end > nl) end = (unsigned)nl;
				for (; at < end; at++) {
					unsigned i = list[at];
					unsigned long long bit = 1ull << (i & 63);
					if (i >= nw || (sbits[i >> 6] & bit)) continue;
					sbits[i >> 6] |= bit;
					batch[nb++] = walls + i;
					if (nb == 8) { found += flush_walls_wide(srow, batch, lx, ly, reach2, scale, deep_s2); nb = 0; }
				}
			}
		} else {
			if (++stamp == 0) { memset(seen, 0, nn * sizeof *seen); stamp = 1; }
			if (x1 >= x0) for (int y = (int)y0; y <= (int)y1; y++) {
				unsigned at = starts[(unsigned)y * g->across + (unsigned)x0], end = starts[(unsigned)y * g->across + (unsigned)x1 + 1];
				if (end > nl) end = (unsigned)nl;
				for (; at < end; at++) {
					unsigned i = list[at];
					if (i >= nw || i >= nn || seen[i] == stamp) continue;
					seen[i] = stamp;
					batch[nb++] = walls + i;
					if (nb == 8) { found += flush_walls_wide(srow, batch, lx, ly, reach2, scale, deep_s2); nb = 0; }
				}
			}
		}
	}
	for (unsigned long i = 0; i < nm; i++) {
		batch[nb++] = moving + i;
		if (nb == 8) { found += flush_walls_wide(srow, batch, lx, ly, reach2, scale, deep_s2); nb = 0; }
	}
	for (int j = 0; j < nb; j++) if (near_it(batch[j], lx, ly, reach2)) { one_wall_wide(srow, batch[j], lx, ly, scale, deep_s2); found++; }
	if (!found) {
		unsigned short v = (unsigned short)(1.9f * 32767.0f), vp = (unsigned short)(1.9f * 32767.0f + 1.0f);
		unsigned long long pack = (unsigned long long)v | ((unsigned long long)v << 16) | ((unsigned long long)vp << 32) | ((unsigned long long)2 << 48);
		unsigned long long *o64 = (unsigned long long *)out;
		for (int k = 0; k < ALL; k++) o64[k] = pack;
		return 0;
	}
	__m256 vmin = _mm256_set1_ps(2.0f);
	const __m256 two = _mm256_set1_ps(2.0f);
	for (int s = 0; s < 4; s++) {
		const float *sr = srow + s * STRIDE;
		float *r = row + s * SIDE;
		for (int k = 0; k < SIDE; k += 8) {
			__m256 v = _mm256_load_ps(sr + k);
			__m256 is = _mm256_load_ps(inv_slant + k);
			__m256 rcp = _mm256_rcp_ps(v);
			rcp = _mm256_mul_ps(rcp, _mm256_fnmadd_ps(v, rcp, two));
			__m256 d = _mm256_mul_ps(is, rcp);
			_mm256_store_ps(r + k, d);
			vmin = _mm256_min_ps(vmin, d);
		}
	}
	{
		__m128 m4 = _mm_min_ps(_mm256_castps256_ps128(vmin), _mm256_extractf128_ps(vmin, 1));
		m4 = _mm_min_ps(m4, _mm_movehl_ps(m4, m4));
		m4 = _mm_min_ss(m4, _mm_shuffle_ps(m4, m4, 1));
		first = _mm_cvtss_f32(m4);
	}
	if (first < 1.0f) {
		float w = l->size * scale / (first > 0.004f ? first : 0.004f) * SIDE + 2.0f;
		while (wide < WIDE && (float)wide < w) wide *= 2;
	}
	memcpy(low + WIDE, row, sizeof row);
	memcpy(low, row + ALL - WIDE, WIDE * sizeof(float));
	memcpy(low + WIDE + ALL, row, WIDE * 3 * sizeof(float));
	memcpy(high, low, sizeof low);
	int lo = (WIDE - wide) & ~7, hi = (WIDE + ALL + wide + 7) & ~7;
	for (int s = 1; s < wide; s *= 2) {
		for (int k = lo; k < hi; k += 8) {
			__m256 l0 = _mm256_load_ps(low + k), l1 = _mm256_loadu_ps(low + k + s);
			__m256 h0 = _mm256_load_ps(high + k), h1 = _mm256_loadu_ps(high + k + s);
			_mm256_store_ps(low + k, _mm256_min_ps(l0, l1));
			_mm256_store_ps(high + k, _mm256_max_ps(h0, h1));
		}
	}
	const __m256 kscale = _mm256_set1_ps(32767.0f), kone = _mm256_set1_ps(1.0f);
	const __m256i vwide = _mm256_set1_epi32(wide << 16), mask16 = _mm256_set1_epi32(0xFFFF);
	for (int k = 0; k < ALL; k += 8) {
		const float *a = low + WIDE + k, *b = high + WIDE + k;
		__m256 rk = _mm256_load_ps(row + k);
		__m256 vn = _mm256_min_ps(rk, _mm256_min_ps(_mm256_loadu_ps(a - wide), _mm256_loadu_ps(a + 1)));
		__m256 vf = _mm256_max_ps(rk, _mm256_max_ps(_mm256_loadu_ps(b - wide), _mm256_loadu_ps(b + 1)));
		__m256i ir = _mm256_and_si256(_mm256_cvttps_epi32(_mm256_mul_ps(rk, kscale)), mask16);
		__m256i in_ = _mm256_cvttps_epi32(_mm256_mul_ps(vn, kscale));
		__m256i if_ = _mm256_and_si256(_mm256_cvttps_epi32(_mm256_fmadd_ps(vf, kscale, kone)), mask16);
		__m256i rn = _mm256_or_si256(ir, _mm256_slli_epi32(in_, 16));
		__m256i fw = _mm256_or_si256(if_, vwide);
		__m256i p0 = _mm256_unpacklo_epi32(rn, fw);
		__m256i p1 = _mm256_unpackhi_epi32(rn, fw);
		__m256i lo_out = _mm256_permute2x128_si256(p0, p1, 0x20);
		__m256i hi_out = _mm256_permute2x128_si256(p0, p1, 0x31);
		_mm256_storeu_si256((__m256i *)(out + k * 4), lo_out);
		_mm256_storeu_si256((__m256i *)(out + k * 4 + 16), hi_out);
	}
	return found;
}

#ifdef __clang__
#pragma clang attribute pop
#else
#pragma GCC pop_options
#endif

static int night_wide(void) {
	static int is = -1;
	if (is < 0) is = __builtin_cpu_supports("avx2") && __builtin_cpu_supports("fma");
	return is;
}
#endif

/* The nearest wall in each direction, and the nearest and the farthest one in the directions beside it, where its soft shadow can fall.
   Returns how many walls the lamp has near it. */
unsigned b2d_lamp_row(const Lamp *l, const Edge *walls, unsigned long nw, const Grid *g, const unsigned *starts, unsigned long ns, const unsigned *list, unsigned long nl, unsigned *seen, unsigned long nn, const Edge *moving, unsigned long nm, unsigned short *restrict out, unsigned long no) {
	if (no < ALL * 4) return 0;
	init_tables();
#ifdef __x86_64__
	if (night_wide()) return lamp_row_wide(l, walls, nw, g, starts, ns, list, nl, seen, nn, moving, nm, out);
#endif
	return lamp_row_any(l, walls, nw, g, starts, ns, list, nl, seen, nn, moving, nm, out);
}
