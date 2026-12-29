/* Which things in a scene in 3D are behind solid boxes. The boxes go into a small picture of how near they are, on the processor. */
#include <stdint.h>
#include <math.h>
#include <string.h>
#ifdef __x86_64__
#include <immintrin.h>
#endif

/* The picture has one number for each pixel: 1 / the distance to the nearest box. 0 is nothing. */
enum { W = 160, H = 96 };
static float map[H][W] __attribute__((aligned(32)));
/* A row or a column of `least` tells the smallest number of a block of 8x8 pixels. */
static float least[H / 8][W / 8] __attribute__((aligned(32)));
static float to[16];
int b2d_hides;
/* How long the rows for x and y are: how much one unit of the world changes them. */
static float wide[2];

/* From the world to the small picture: x and y in pixels, and 1 / the distance. Returns 0 for a point that is not in front of the camera. */
static inline int project(const float *p, float *q) {
	float w = to[3] * p[0] + to[7] * p[1] + to[11] * p[2] + to[15];
	if (w < 0.05f) return 0;
	w = 1.0f / w;
	q[0] = ((to[0] * p[0] + to[4] * p[1] + to[8] * p[2] + to[12]) * w * 0.5f + 0.5f) * W;
	q[1] = ((to[1] * p[0] + to[5] * p[1] + to[9] * p[2] + to[13]) * w * 0.5f + 0.5f) * H;
	q[2] = w;
	return 1;
}

void b2d_hide_start(const float *matrix) {
	memcpy(to, matrix, 64);
	for (int i = 0; i < 2; i++) wide[i] = sqrtf(to[i] * to[i] + to[4 + i] * to[4 + i] + to[8 + i] * to[8 + i]);
	memset(map, 0, sizeof map);
	memset(least, 0, sizeof least);
	b2d_hides = 0;
}

/* The four corners of each side (-x, +x, -y, +y, -z, +z), and the face adjacent across each of its four edges. */
static const unsigned char side[6][4] = { {0, 2, 6, 4}, {1, 3, 7, 5}, {0, 1, 5, 4}, {2, 3, 7, 6}, {0, 1, 3, 2}, {4, 5, 7, 6} };
static const unsigned char adj[6][4] = { {4, 3, 5, 2}, {4, 3, 5, 2}, {4, 1, 5, 0}, {4, 1, 5, 0}, {2, 1, 3, 0}, {2, 1, 3, 0} };

void b2d_hide_stop(void) { b2d_hides = 0; }

static inline int covered_any(float x0, float x1, float y0, float y1, float near) {
	int xa = x0 < 0 ? 0 : (int)x0, xb = x1 > W - 1 ? W - 1 : (int)x1, ya = y0 < 0 ? 0 : (int)y0, yb = y1 > H - 1 ? H - 1 : (int)y1;
	if (xa > xb || ya > yb) return 0;
	if ((xa >> 3) == (xb >> 3) && (ya >> 3) == (yb >> 3) && least[ya >> 3][xa >> 3] > near) return 1;
	for (int y = ya; y <= yb; ) {
		int next = (y | 7) + 1 < yb + 1 ? (y | 7) + 1 : yb + 1;
		for (int x = xa; x <= xb; ) {
			int end = (x | 7) + 1 < xb + 1 ? (x | 7) + 1 : xb + 1;
			if (least[y >> 3][x >> 3] <= near) for (int i = y; i < next; i++) for (int k = x; k < end; k++) if (map[i][k] <= near) return 0;
			x = end;
		}
		y = next;
	}
	return 1;
}

#ifdef __x86_64__
#ifdef __clang__
#pragma clang attribute push(__attribute__((target("avx2,fma"))), apply_to = function)
#else
#pragma GCC push_options
#pragma GCC target("avx2,fma")
#endif

static int covered_wide(float x0, float x1, float y0, float y1, float near) {
	int xa = x0 < 0 ? 0 : (int)x0, xb = x1 > W - 1 ? W - 1 : (int)x1, ya = y0 < 0 ? 0 : (int)y0, yb = y1 > H - 1 ? H - 1 : (int)y1;
	if (xa > xb || ya > yb) return 0;
	if ((xa >> 3) == (xb >> 3) && (ya >> 3) == (yb >> 3) && least[ya >> 3][xa >> 3] > near) return 1;
	const __m256 vnear = _mm256_set1_ps(near);
	for (int y = ya; y <= yb; ) {
		int next = (y | 7) + 1 < yb + 1 ? (y | 7) + 1 : yb + 1;
		for (int x = xa; x <= xb; ) {
			int end = (x | 7) + 1 < xb + 1 ? (x | 7) + 1 : xb + 1;
			if (least[y >> 3][x >> 3] <= near) {
				int tx = x & ~7;
				int mask = ((1 << (end - tx)) - 1) & ~((1 << (x - tx)) - 1);
				for (int i = y; i < next; i++) {
					__m256 v = _mm256_load_ps(map[i] + tx);
					if (_mm256_movemask_ps(_mm256_cmp_ps(v, vnear, _CMP_LE_OQ)) & mask) return 0;
				}
			}
			x = end;
		}
		y = next;
	}
	return 1;
}

static void raster_row_wide(float *row, int a, int b, const float p[3][2], int planes) {
	int x = a;
	if (b - a >= 7) {
		const __m256 ramp = _mm256_setr_ps(0.0f, 1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f, 7.0f);
		__m256 vx = _mm256_add_ps(_mm256_set1_ps((float)x), ramp);
		__m256 eight = _mm256_set1_ps(8.0f);
		__m256 s0 = _mm256_set1_ps(p[0][0]), c0 = _mm256_set1_ps(p[0][1]);
		if (planes == 1) {
			for (; x + 7 <= b; x += 8) {
				__m256 v = _mm256_fmadd_ps(s0, vx, c0);
				_mm256_storeu_ps(row + x, _mm256_max_ps(_mm256_loadu_ps(row + x), v));
				vx = _mm256_add_ps(vx, eight);
			}
		} else {
			__m256 s1 = _mm256_set1_ps(p[1][0]), c1 = _mm256_set1_ps(p[1][1]);
			if (planes == 2) {
				for (; x + 7 <= b; x += 8) {
					__m256 v = _mm256_min_ps(_mm256_fmadd_ps(s0, vx, c0), _mm256_fmadd_ps(s1, vx, c1));
					_mm256_storeu_ps(row + x, _mm256_max_ps(_mm256_loadu_ps(row + x), v));
					vx = _mm256_add_ps(vx, eight);
				}
			} else {
				__m256 s2 = _mm256_set1_ps(p[2][0]), c2 = _mm256_set1_ps(p[2][1]);
				for (; x + 7 <= b; x += 8) {
					__m256 v = _mm256_min_ps(_mm256_min_ps(_mm256_fmadd_ps(s0, vx, c0), _mm256_fmadd_ps(s1, vx, c1)), _mm256_fmadd_ps(s2, vx, c2));
					_mm256_storeu_ps(row + x, _mm256_max_ps(_mm256_loadu_ps(row + x), v));
					vx = _mm256_add_ps(vx, eight);
				}
			}
		}
	}
	for (; x <= b; x++) {
		float v = p[0][0] * (float)x + p[0][1];
		if (planes > 1) { float v1 = p[1][0] * (float)x + p[1][1]; if (v1 < v) v = v1; }
		if (planes > 2) { float v2 = p[2][0] * (float)x + p[2][1]; if (v2 < v) v = v2; }
		if (v > row[x]) row[x] = v;
	}
}

static void update_least_wide(int ya, int yb, int xa, int xb) {
	for (int y = ya >> 3; y <= yb >> 3; y++) {
		int ry = y << 3;
		for (int x = xa >> 3; x <= xb >> 3; x++) {
			int rx = x << 3;
			__m256 m0 = _mm256_min_ps(_mm256_load_ps(map[ry] + rx), _mm256_load_ps(map[ry + 1] + rx));
			__m256 m1 = _mm256_min_ps(_mm256_load_ps(map[ry + 2] + rx), _mm256_load_ps(map[ry + 3] + rx));
			__m256 m2 = _mm256_min_ps(_mm256_load_ps(map[ry + 4] + rx), _mm256_load_ps(map[ry + 5] + rx));
			__m256 m3 = _mm256_min_ps(_mm256_load_ps(map[ry + 6] + rx), _mm256_load_ps(map[ry + 7] + rx));
			__m256 low = _mm256_min_ps(_mm256_min_ps(m0, m1), _mm256_min_ps(m2, m3));
			__m128 m4 = _mm_min_ps(_mm256_castps256_ps128(low), _mm256_extractf128_ps(low, 1));
			m4 = _mm_min_ps(m4, _mm_movehl_ps(m4, m4));
			m4 = _mm_min_ss(m4, _mm_shuffle_ps(m4, m4, 1));
			least[y][x] = _mm_cvtss_f32(m4);
		}
	}
}

#ifdef __clang__
#pragma clang attribute pop
#else
#pragma GCC pop_options
#endif

static int hide_wide(void) {
	static int is = -1;
	if (is < 0) is = __builtin_cpu_supports("avx2") && __builtin_cpu_supports("fma");
	return is;
}
#define COVERED(x0, x1, y0, y1, near) (hide_wide() ? covered_wide(x0, x1, y0, y1, near) : covered_any(x0, x1, y0, y1, near))
#else
#define COVERED(x0, x1, y0, y1, near) covered_any(x0, x1, y0, y1, near)
#endif

/* Add solid boxes: the middle, and half of the size. */
static void hide_box(const float *box, const float *eye, int use_wide) {
	float q[8][3], line[12][4], plane[3][3], x0 = W, x1 = 0, y0 = H, y1 = 0;
	int front[6], lines = 0, planes = 0, ok = 1;
	float mx = 0, my = 0, near = 0;
	for (int i = 0; i < 8; i++) {
		float p[3] = {
			box[0] + (i & 1 ? box[3] : -box[3]),
			box[1] + (i & 2 ? box[4] : -box[4]),
			box[2] + (i & 4 ? box[5] : -box[5])
		};
		if (!project(p, q[i])) return;
		mx += q[i][0]; my += q[i][1];
		if (q[i][2] > near) near = q[i][2];
		if (q[i][0] < x0) x0 = q[i][0];
		if (q[i][0] > x1) x1 = q[i][0];
		if (q[i][1] < y0) y0 = q[i][1];
		if (q[i][1] > y1) y1 = q[i][1];
	}
	if (x1 - x0 < 2 || y1 - y0 < 2 || x1 <= 0 || y1 <= 0 || x0 >= W || y0 >= H) return;
	/* The boxes come from near to far, so many are behind others already. */
	if (b2d_hides && COVERED(x0, x1, y0, y1, near)) return;
	mx *= 0.125f; my *= 0.125f;
	for (int k = 0; k < 3; k++) {
		front[k * 2] = eye[k] < box[k] - box[k + 3];
		front[k * 2 + 1] = eye[k] > box[k] + box[k + 3];
	}
	for (int s = 0; s < 6; s++) {
		if (!front[s]) continue;
		const float *a = q[side[s][0]], *b = q[side[s][1]], *c = q[side[s][3]];
		float ux = b[0] - a[0], uy = b[1] - a[1], vx = c[0] - a[0], vy = c[1] - a[1], uz = b[2] - a[2], vz = c[2] - a[2], d = ux * vy - uy * vx;
		if (fabsf(d) < 1e-3f || planes == 3) { ok = 0; break; }
		float inv_d = 1.0f / d;
		plane[planes][0] = (uz * vy - vz * uy) * inv_d;
		plane[planes][1] = (vz * ux - uz * vx) * inv_d;
		plane[planes][2] = a[2] - plane[planes][0] * a[0] - plane[planes][1] * a[1];
		planes++;
		/* An edge is on the silhouette iff the adjacent face across it does not face the camera. */
		for (int e = 0; e < 4; e++) {
			if (front[adj[s][e]]) continue;
			int i = side[s][e], j = side[s][(e + 1) & 3];
			float A = q[i][1] - q[j][1], B = q[j][0] - q[i][0], C = -(A * q[i][0] + B * q[i][1]);
			if (A * mx + B * my + C < 0) { A = -A; B = -B; C = -C; }
			C -= (fabsf(A) + fabsf(B)) * 0.5f;
			line[lines][0] = A; line[lines][1] = B; line[lines][2] = C;
			line[lines][3] = fabsf(A) >= 1e-6f ? -1.0f / A : 0.0f;
			lines++;
		}
	}
	if (!ok || !planes) return;
	int xa = x0 < 0 ? 0 : (int)x0, xb = x1 > W - 1 ? W - 1 : (int)x1, ya = y0 < 0 ? 0 : (int)y0, yb = y1 > H - 1 ? H - 1 : (int)y1;
	float base_c[3];
	for (int i = 0; i < planes; i++) {
		const float *s = plane[i];
		base_c[i] = s[2] - (fabsf(s[0]) + fabsf(s[1])) * 0.5f + s[0] * 0.5f;
	}
	for (int y = ya; y <= yb; y++) {
		float from = (float)xa + 0.5f, end = (float)xb + 0.5f, py = (float)y + 0.5f;
		for (int i = 0; i < lines; i++) {
			float rest = line[i][1] * py + line[i][2];
			float inv_a = line[i][3];
			if (inv_a == 0.0f) { if (rest < 0) end = -1; continue; }
			float cut = rest * inv_a;
			if (line[i][0] > 0) { if (cut > from) from = cut; }
			else { if (cut < end) end = cut; }
		}
		if (from > end) continue;
		int a = (int)ceilf(from - 0.5f), b = (int)floorf(end - 0.5f);
		if (a < 0) a = 0;
		if (b > W - 1) b = W - 1;
		if (a > b) continue;
		float p[3][2];
		for (int i = 0; i < planes; i++) {
			p[i][0] = plane[i][0];
			p[i][1] = plane[i][1] * py + base_c[i];
		}
#ifdef __x86_64__
		if (use_wide) { raster_row_wide(map[y], a, b, p, planes); continue; }
#else
		(void)use_wide;
#endif
		float *row = map[y];
		for (int x = a; x <= b; x++) {
			float v = p[0][0] * (float)x + p[0][1];
			if (planes > 1) { float v1 = p[1][0] * (float)x + p[1][1]; if (v1 < v) v = v1; }
			if (planes > 2) { float v2 = p[2][0] * (float)x + p[2][1]; if (v2 < v) v = v2; }
			if (v > row[x]) row[x] = v;
		}
	}
	b2d_hides = 1;
#ifdef __x86_64__
	if (use_wide) { update_least_wide(ya, yb, xa, xb); return; }
#endif
	for (int y = ya >> 3; y <= yb >> 3; y++) for (int x = xa >> 3; x <= xb >> 3; x++) {
		float low[8];
		memcpy(low, map[y * 8] + x * 8, sizeof low);
		for (int i = 1; i < 8; i++) for (int k = 0; k < 8; k++) low[k] = low[k] < map[y * 8 + i][x * 8 + k] ? low[k] : map[y * 8 + i][x * 8 + k];
		for (int k = 4; k; k >>= 1) for (int i = 0; i < k; i++) low[i] = low[i] < low[i + k] ? low[i] : low[i + k];
		least[y][x] = low[0];
	}
}

typedef struct { float far; unsigned at; } BoxOrder;
static void sort_boxes(BoxOrder *a, unsigned n) {
	/* Shell sort with Ciura gaps: fast on small N, no recursion, avoids O(N^2) worst-case up to 1024 boxes. */
	static const unsigned gaps[] = { 301, 132, 57, 23, 10, 4, 1 };
	for (int g = 0; g < 7; g++) {
		unsigned gap = gaps[g];
		for (unsigned i = gap; i < n; i++) {
			BoxOrder v = a[i];
			unsigned k = i;
			for (; k >= gap && a[k - gap].far > v.far; k -= gap) a[k] = a[k - gap];
			a[k] = v;
		}
	}
}

void b2d_hide_boxes(const float *box, uint64_t n, const float *eye) {
	static BoxOrder order[1024];
	int use_wide = 0;
#ifdef __x86_64__
	use_wide = hide_wide();
#endif
	if (n > 1024) n = 1024;
	for (unsigned i = 0; i < n; i++) {
		float d = 0;
		for (int j = 0; j < 3; j++) { float v = fmaxf(fabsf(box[i * 6 + (unsigned)j] - eye[j]) - box[i * 6 + 3 + (unsigned)j], 0.0f); d += v * v; }
		order[i].far = d; order[i].at = i;
	}
	sort_boxes(order, (unsigned)n);
	for (unsigned i = 0; i < n; i++) hide_box(box + order[i].at * 6, eye, use_wide);
}

/* Is a ball behind solid boxes? This is quicker than a box, and right for small things. */
int b2d_hidden_ball(const float *p, float r) {
	float w, x, y, a, b;
	if (!b2d_hides) return 0;
	w = to[3] * p[0] + to[7] * p[1] + to[11] * p[2] + to[15];
	if (w - r < 0.05f) return 0;
	float inv_w = 1.0f / w, inv_near = 1.0f / (w - r);
	x = (to[0] * p[0] + to[4] * p[1] + to[8] * p[2] + to[12]) * inv_w;
	y = (to[1] * p[0] + to[5] * p[1] + to[9] * p[2] + to[13]) * inv_w;
	a = r * (wide[0] + fabsf(x)) * inv_near;
	b = r * (wide[1] + fabsf(y)) * inv_near;
	return COVERED(((x - a) * 0.5f + 0.5f) * W, ((x + a) * 0.5f + 0.5f) * W, ((y - b) * 0.5f + 0.5f) * H, ((y + b) * 0.5f + 0.5f) * H, inv_near);
}

/* Is all of this box behind solid ones? */
int b2d_hidden(const float *middle, const float *half) {
	float x0 = 1e30f, x1 = -1e30f, y0 = 1e30f, y1 = -1e30f, near = 0;
	if (!b2d_hides) return 0;
	for (int i = 0; i < 8; i++) {
		float p[3] = {
			middle[0] + (i & 1 ? half[0] : -half[0]),
			middle[1] + (i & 2 ? half[1] : -half[1]),
			middle[2] + (i & 4 ? half[2] : -half[2])
		}, q[3];
		if (!project(p, q)) return 0;
		if (q[0] < x0) x0 = q[0];
		if (q[0] > x1) x1 = q[0];
		if (q[1] < y0) y0 = q[1];
		if (q[1] > y1) y1 = q[1];
		if (q[2] > near) near = q[2];
	}
	return COVERED(x0, x1, y0, y1, near);
}
