/* Many lamps in a scene in 3D. The picture is cut into cells, and each cell has one bit for each lamp that reaches it. */
#include <math.h>
#include <stdint.h>
#include <string.h>

/* These are the same in src/light.blood and in the shaders. */
enum { WIDE = 16, HIGH = 9, DEEP = 24, MOST = 128, LAYERS = 16 };
typedef struct { float at[3], reach, light[3], layer, way[3], wide; } Lamp;
/* The camera: its sides, its place, how far the edges of the picture are from its middle 1 unit away, where that middle is, and the steps into
   the depth. The middle is not straight ahead for the eye of a headset. */
typedef struct { float right[3], up[3], back[3], eye[3], tan_x, tan_y, mid_x, mid_y, first, steps; } Eye;

static inline float dot(const float *a, const float *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
static inline int within(float v, int most) { return v < 0 ? 0 : v > (float)most ? most : (int)v; }

/* `block` gets the lamps in the form of the shader: places, lights, directions and the matrices of their shadow maps. */
void b2d_lamps(const Lamp *l, size_t n, const float *maps, size_t matrices, const Eye *e, uint64_t block, unsigned *cells, size_t all) {
	float *at = (float *)(uintptr_t)block, *light = at + MOST * 4, *way = light + MOST * 4;
	float edge[DEEP + 1], inv_from[DEEP], inv_to[DEEP];
	if (n > MOST) n = MOST;
	if (matrices > LAYERS) matrices = LAYERS;
	memcpy(way + MOST * 4, maps, matrices * 64);
	memset(cells, 0, all * 4);
	if (all < (uint64_t)WIDE * HIGH * DEEP * 4) return;
	/* Compute the 24 exponential slice depths with one exp2f instead of 24. */
	float step_mul = exp2f(1.0f / e->steps);
	float inv_tx = 1.0f / e->tan_x, inv_ty = 1.0f / e->tan_y;
	edge[0] = 0.0f;
	edge[1] = e->first * step_mul;
	for (int i = 2; i < DEEP; i++) edge[i] = edge[i - 1] * step_mul;
	edge[DEEP] = 1e30f;
	for (int s = 0; s < DEEP; s++) {
		float f = edge[s] < 1e-3f ? 1e-3f : edge[s];
		inv_from[s] = 1.0f / f;
		inv_to[s] = 1.0f / edge[s + 1];
	}
	for (uint64_t i = 0; i < n; i++, l++, at += 4, light += 4, way += 4) {
		float r = l->reach, c[3], d[3], x, y, z;
		int spot = l->wide > 0;
		memcpy(at, l->at, 12);
		at[3] = 1.0f / (r * r);
		memcpy(light, l->light, 12);
		light[3] = l->layer;
		memcpy(c, l->at, 12);
		if (spot) {
			/* From the edge of its light to three quarters of the way to the middle, it gets brighter. */
			float outer = cosf(l->wide), inner = cosf(l->wide * 0.7f), k = 1.0f / (inner - outer);
			for (int j = 0; j < 3; j++) way[j] = l->way[j] * k;
			way[3] = outer * k;
			if (l->wide < 0.78f) {
				/* A cone fits into a smaller ball. */
				r /= 2.0f * outer;
				for (int j = 0; j < 3; j++) c[j] += l->way[j] * r;
			}
		} else {
			way[0] = way[1] = way[2] = 0.0f;
			way[3] = -1.0f;
		}
		for (int j = 0; j < 3; j++) d[j] = c[j] - e->eye[j];
		x = dot(d, e->right); y = dot(d, e->up); z = -dot(d, e->back);
		if (z + r <= 0.0f) continue;
		float r2 = r * r;
		unsigned bit = 1u << (i & 31);
		int word = (int)(i >> 5);
		for (int s = 0; s < DEEP; s++) {
			float from = edge[s], to = edge[s + 1], off, k, x0, x1, y0, y1;
			if (to < z - r) continue;
			if (from > z + r) break;
			off = z < from ? from - z : z > to ? z - to : 0.0f;
			float rem = r2 - off * off;
			k = rem > 0.0f ? sqrtf(rem) : 0.0f;
			float if_ = inv_from[s], it = inv_to[s];
			x0 = x - k; x1 = x + k; y0 = y - k; y1 = y + k;
			x0 = (x0 * (x0 < 0.0f ? if_ : it) - e->mid_x) * inv_tx; x1 = (x1 * (x1 > 0.0f ? if_ : it) - e->mid_x) * inv_tx;
			y0 = (y0 * (y0 < 0.0f ? if_ : it) - e->mid_y) * inv_ty; y1 = (y1 * (y1 > 0.0f ? if_ : it) - e->mid_y) * inv_ty;
			if (x0 > 1.0f || x1 < -1.0f || y0 > 1.0f || y1 < -1.0f) continue;
			int a = within((x0 * 0.5f + 0.5f) * WIDE, WIDE - 1), b = within((x1 * 0.5f + 0.5f) * WIDE, WIDE - 1);
			int f = within((y0 * 0.5f + 0.5f) * HIGH, HIGH - 1), g = within((y1 * 0.5f + 0.5f) * HIGH, HIGH - 1);
			unsigned *slice = cells + (s * HIGH * WIDE) * 4 + word;
			for (int row = f; row <= g; row++) {
				unsigned *dst = slice + (row * WIDE + a) * 4;
				for (int col = a; col <= b; col++, dst += 4) *dst |= bit;
			}
		}
	}
}
