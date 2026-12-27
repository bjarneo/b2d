/* Ground from heights and pieces of blocks, as shapes for Box3D. A change of a block or of a height costs nearly nothing:
   there is no list of triangles, and each question makes the triangles that it needs. */
#include "grid3.h"
#include "box3d/constants.h"
#include <float.h>
#include <math.h>

/* A place in cells, as a whole number between two limits. Works for all numbers, also for those that are none. */
static inline int cell(float v, int low, int high) { return v > (float)low ? v < (float)high ? (int)floorf(v) : high : low; }

/* Blocks: the number of a triangle is y, z, x (4 bits each), the side (3 bits), and which half of the side. */

/* The six sides: -x, +x, -y, +y, -z, +z. For each, the two directions along it, so that u x v looks to the outside. */
static const signed char side_u[6] = { 2, 1, 0, 2, 1, 0 }, side_v[6] = { 1, 2, 2, 0, 0, 1 };
/* The corners of the two triangles, as u and v. */
static const unsigned char half_u[2][3] = { { 0, 1, 1 }, { 1, 0, 0 } }, half_v[2][3] = { { 0, 0, 1 }, { 1, 1, 0 } };
/* Where the edges look: -v, +u, or the other half; +v, -u, or the other half. */
static const signed char edge_axis[2][3] = { { 1, 0, -1 }, { 1, 0, -1 } }, edge_way[2][3] = { { -1, 1, 0 }, { 1, -1, 0 } };

static inline void corner_at(const int c[3], int side, int half, int k, int to[3]) {
	to[0] = c[0], to[1] = c[1], to[2] = c[2];
	to[side >> 1] += side & 1;
	to[side_u[side]] += half_u[half][k];
	to[side_v[side]] += half_v[half][k];
}
static inline b3Vec3 block_point(const Blocks *b, const int c[3]) {
	return (b3Vec3){ (float)(b->x + c[0]) * b->size, (float)(b->y + c[1]) * b->size, (float)(b->z + c[2]) * b->size };
}
static b3Triangle block_triangle(const Blocks *b, int index) {
	int c[3] = { index >> 4 & 15, index >> 12 & 15, index >> 8 & 15 };
	b3Triangle t;
	int id[3];
	for (int k = 0; k < 3; k++) {
		int p[3];
		corner_at(c, index >> 1 & 7, index & 1, k, p);
		t.vertices[k] = block_point(b, p);
		id[k] = (p[1] * 17 + p[2]) * 17 + p[0];
	}
	t.i1 = id[0], t.i2 = id[1], t.i3 = id[2];
	return t;
}
static bool block_neighbor(const Blocks *b, int index, int edge, b3Vec3 *normal) {
	int c[3] = { index >> 4 & 15, index >> 12 & 15, index >> 8 & 15 }, side = index >> 1 & 7, half = index & 1;
	int n[3] = { 0, 0, 0 }, t[3] = { 0, 0, 0 };
	n[side >> 1] = side & 1 ? 1 : -1;
	if (edge < 2) {
		t[edge_axis[half][edge] ? side_v[side] : side_u[side]] = edge_way[half][edge];
		/* A block in front of the edge: the ground goes up there. */
		if (block_at(b, c[0] + n[0] + t[0], c[1] + n[1] + t[1], c[2] + n[2] + t[2])) n[0] = -t[0], n[1] = -t[1], n[2] = -t[2];
		/* No block behind the edge: the block ends there. */
		else if (!block_at(b, c[0] + t[0], c[1] + t[1], c[2] + t[2])) n[0] = t[0], n[1] = t[1], n[2] = t[2];
	}
	*normal = (b3Vec3){ (float)n[0], (float)n[1], (float)n[2] };
	return true;
}
/* The blocks around a corner, and how many they are. */
static int around(const Blocks *b, const int p[3], int only[3]) {
	int n = 0;
	for (int k = 0; k < 8; k++) {
		int c[3] = { p[0] - (k & 1), p[1] - (k >> 1 & 1), p[2] - (k >> 2) };
		if (block_at(b, c[0], c[1], c[2])) n++, only[0] = c[0], only[1] = c[1], only[2] = c[2];
	}
	return n;
}
static inline int block_index(int x, int y, int z, int side, int half) { return ((y << 4 | z) << 4 | x) << 4 | side << 1 | half; }

static void block_query(const Blocks *b, b3AABB box, b3MeshQueryFcn *f, void *to) {
	float k = 1.0f / b->size;
	int x0 = cell(box.lowerBound.x * k - (float)b->x, 0, 16), x1 = cell(box.upperBound.x * k - (float)b->x, -1, 15);
	int y0 = cell(box.lowerBound.y * k - (float)b->y, 0, 16), y1 = cell(box.upperBound.y * k - (float)b->y, -1, 15);
	int z0 = cell(box.lowerBound.z * k - (float)b->z, 0, 16), z1 = cell(box.upperBound.z * k - (float)b->z, -1, 15);
	unsigned wide;
	/* A block whose side is exactly at the edge of the box also counts. */
	if (x0 > 0) x0--;
	if (y0 > 0) y0--;
	if (z0 > 0) z0--;
	if (x0 > x1 || y0 > y1 || z0 > z1) return;
	wide = ((2u << x1) - (1u << x0)) << 1;
	for (int y = y0; y <= y1; y++) {
		for (int z = z0; z <= z1; z++) {
			unsigned r = b->rows[y + 1][z + 1], left = r & wide;
			/* The sides that no other block hides. */
			unsigned open[6] = { ~(r << 1), ~(r >> 1), ~b->rows[y][z + 1], ~b->rows[y + 2][z + 1], ~b->rows[y + 1][z], ~b->rows[y + 1][z + 2] };
			while (left) {
				int bit = __builtin_ctz(left), c[3] = { bit - 1, y, z };
				left &= left - 1;
				for (int side = 0; side < 6; side++) {
					int p[4][3], n = side >> 1, end;
					float at;
					if (!(open[side] >> bit & 1)) continue;
					end = c[n] + (side & 1);
					at = (float)((n == 0 ? b->x : n == 1 ? b->y : b->z) + end) * b->size;
					if (at < (&box.lowerBound.x)[n] || at > (&box.upperBound.x)[n]) continue;
					corner_at(c, side, 0, 0, p[0]), corner_at(c, side, 0, 1, p[1]), corner_at(c, side, 0, 2, p[2]), corner_at(c, side, 1, 1, p[3]);
					{
						b3Vec3 v[4] = { block_point(b, p[0]), block_point(b, p[1]), block_point(b, p[2]), block_point(b, p[3]) };
						f(v[0], v[1], v[2], block_index(c[0], y, z, side, 0), to);
						f(v[2], v[3], v[0], block_index(c[0], y, z, side, 1), to);
					}
				}
			}
		}
	}
}

/* Fast non-negative integer clamp: for `low >= 0`, `(int)v == (int)floorf(v)` whenever `v > low`. */
static inline int cell_pos(float v, int low, int high) { return v > (float)low ? (v < (float)high ? (int)v : high) : low; }

/* Shared inner DDA for a single 16x16x16 piece using precomputed block-space `from_b`, `way_b`, `inv_b` and entry interval `[t, end]`. */
b3CastOutput b2d_block_ray_fast(const Blocks *b, const b3RayCastInput *in, const float from_b[3], const float way_b[3], const float inv_b[3], const int go[3], float t, float end, int last) {
	b3CastOutput out = { 0 };
	float from[3] = { from_b[0] - (float)b->x, from_b[1] - (float)b->y, from_b[2] - (float)b->z };
	float bias[3], next[3];
	int c[3], add1[3], add4[3];
	for (int n = 0; n < 3; n++) {
		bias[n] = -from[n] * inv_b[n];
		add1[n] = go[n] > 0 ? 1 : 0;
		add4[n] = go[n] > 0 ? 4 : 0;
		float at = from[n] + way_b[n] * t;
		c[n] = n == last ? (go[n] > 0 ? 0 : 15) : cell_pos(at, 0, 15);
		if (n != last && go[n] < 0 && at == (float)c[n] && c[n] > 0) c[n]--;
		next[n] = go[n] ? (float)(c[n] + add1[n]) * inv_b[n] + bias[n] : FLT_MAX;
	}
	int cur = block_at(b, c[0], c[1], c[2]);
	/* The block where the ray comes in, unless the ray comes from a block. */
	if (last >= 0 && cur) {
		int p[3] = { c[0], c[1], c[2] };
		p[last] -= go[last];
		if (!block_at(b, p[0], p[1], p[2])) goto hit;
	}
	/* A completely solid 16x16x16 piece has no air inside, so once past the entry face no air-to-solid hit is possible. */
	if (b->count == 4096) return out;
	int cbit = coarse_bit(c[0], c[1], c[2]);
	for (;;) {
		if (!cur ? !(b->coarse >> cbit & 1) : (b->full >> cbit & 1)) {
			/* Uniform 4x4x4 sub-cube (all air when in air, or all solid when in rock): jump straight to its exit face. */
			float leave = FLT_MAX;
			int n = 0;
			for (int j = 0; j < 3; j++) if (go[j]) {
				float at = (float)((c[j] & ~3) + add4[j]) * inv_b[j] + bias[j];
				if (at < leave) leave = at, n = j;
			}
			if (!(leave <= end)) return out;
			int was = cur;
			t = leave, last = n;
			for (int j = 0; j < 3; j++) if (go[j]) {
				int low = c[j] & ~3;
				if (j == n) c[j] = go[j] > 0 ? low + 4 : low - 1;
				else c[j] = cell_pos(from[j] + way_b[j] * t, low, low + 3);
			}
			if ((unsigned)c[n] > 15u) return out;
			for (int j = 0; j < 3; j++) if (go[j]) next[j] = (float)(c[j] + add1[j]) * inv_b[j] + bias[j];
			cur = block_at(b, c[0], c[1], c[2]);
			if (!was && cur) break;
			cbit = coarse_bit(c[0], c[1], c[2]);
			continue;
		}
		int n = next[0] < next[1] ? (next[0] < next[2] ? 0 : 2) : (next[1] < next[2] ? 1 : 2);
		float nt = next[n];
		if (!(nt <= end)) return out;
		int was = cur;
		t = nt, last = n;
		int prev_cell = c[n];
		c[n] = prev_cell + go[n];
		if ((unsigned)c[n] > 15u) return out;
		next[n] = (float)(c[n] + add1[n]) * inv_b[n] + bias[n];
		cur = block_at(b, c[0], c[1], c[2]);
		if (!was && cur) break;
		if ((prev_cell ^ c[n]) & 4) cbit = coarse_bit(c[0], c[1], c[2]);
	}
hit:
	out.hit = true;
	out.fraction = t < 0.0f ? 0.0f : t;
	out.point = b3MulAdd(in->origin, out.fraction, in->translation);
	(&out.normal.x)[last] = (float)-go[last];
	out.triangleIndex = block_index(c[0], c[1], c[2], last << 1 | (go[last] < 0), 0);
	return out;
}

/* Go from block to block along a ray. Only the way from the air into a block counts. */
static b3CastOutput block_ray(const Blocks *b, const b3RayCastInput *in) {
	b3CastOutput out = { 0 };
	if (!b->coarse) return out;
	float k = 1.0f / b->size;
	float from_b[3] = { in->origin.x * k, in->origin.y * k, in->origin.z * k };
	float way_b[3] = { in->translation.x * k, in->translation.y * k, in->translation.z * k };
	float inv_b[3], t = 0.0f, end = in->maxFraction;
	int go[3], last = -1;
	const int base[3] = { b->x, b->y, b->z };
	for (int n = 0; n < 3; n++) {
		float f = from_b[n] - (float)base[n];
		go[n] = way_b[n] > 0.0f ? 1 : way_b[n] < 0.0f ? -1 : 0;
		if (!go[n]) {
			if (!(f >= 0.0f && f <= 16.0f)) return out;
			inv_b[n] = 0.0f;
		} else {
			inv_b[n] = 1.0f / way_b[n];
			float p = -f * inv_b[n], q = (16.0f - f) * inv_b[n], a = p < q ? p : q, z = p < q ? q : p;
			if (a > t) t = a, last = n;
			if (z < end) end = z;
		}
	}
	if (!(t <= end)) return out;
	return b2d_block_ray_fast(b, in, from_b, way_b, inv_b, go, t, end, last);
}

/* Ground */

static inline bool there(const Ground *g, int i, int j) { return g->at[j * g->w + i] > NONE_BELOW; }
static inline b3Vec3 ground_point(const Ground *g, int i, int j) { return (b3Vec3){ g->x + (float)i * g->cell, g->at[j * g->w + i], g->z + (float)j * g->cell }; }
static inline bool whole(const Ground *g, int i, int j, int half) { return there(g, i, j) && there(g, i + 1, j + 1) && (half ? there(g, i + 1, j) : there(g, i, j + 1)); }

static b3Triangle ground_triangle(const Ground *g, int index) {
	int c = index >> 1, j = c / (g->w - 1), i = c - j * (g->w - 1), a = j * g->w + i, b = a + g->w;
	b3Triangle t;
	t.vertices[0] = ground_point(g, i, j);
	t.i1 = a;
	if (index & 1) {
		t.vertices[1] = ground_point(g, i + 1, j + 1), t.vertices[2] = ground_point(g, i + 1, j);
		t.i2 = b + 1, t.i3 = a + 1;
	} else {
		t.vertices[1] = ground_point(g, i, j + 1), t.vertices[2] = ground_point(g, i + 1, j + 1);
		t.i2 = b, t.i3 = b + 1;
	}
	return t;
}
static inline b3Vec3 lean(const b3Triangle *t) { return b3Normalize(b3Cross(b3Sub(t->vertices[1], t->vertices[0]), b3Sub(t->vertices[2], t->vertices[0]))); }
static bool ground_neighbor(const Ground *g, int index, int edge, b3Vec3 *normal) {
	int c = index >> 1, j = c / (g->w - 1), i = c - j * (g->w - 1), half = index & 1;
	b3Triangle t;
	if (half ? edge == 1 : edge == 0) i += half ? 1 : -1;
	else if (half ? edge == 2 : edge == 1) j += half ? -1 : 1;
	if (i < 0 || j < 0 || i >= g->w - 1 || j >= g->d - 1 || !whole(g, i, j, !half)) return false;
	t = ground_triangle(g, 2 * (j * (g->w - 1) + i) + !half);
	*normal = lean(&t);
	return true;
}
static int ground_fan(const Ground *g, int corner, int to[6]) {
	static const signed char at[6][3] = { { 0, 0, 0 }, { 0, 0, 1 }, { -1, 0, 1 }, { 0, -1, 0 }, { -1, -1, 0 }, { -1, -1, 1 } };
	int j = corner / g->w, i = corner - j * g->w, n = 0;
	for (int k = 0; k < 6; k++) {
		int a = i + at[k][0], b = j + at[k][1];
		if (a >= 0 && b >= 0 && a < g->w - 1 && b < g->d - 1 && whole(g, a, b, at[k][2])) to[n++] = 2 * (b * (g->w - 1) + a) + at[k][2];
	}
	return n;
}
/* A corner is sharp when no edge at it goes up, and one of them goes down. */
static bool ground_convex(const Ground *g, int corner) {
	int fan[6], n = ground_fan(g, corner, fan), sharp = 0;
	for (int k = 0; k < n; k++) {
		b3Triangle t = ground_triangle(g, fan[k]);
		int id[3] = { t.i1, t.i2, t.i3 };
		b3Vec3 own = lean(&t);
		for (int e = 0; e < 3; e++) {
			b3Vec3 other, along;
			float up;
			if (id[e] != corner && id[(e + 1) % 3] != corner) continue;
			if (!ground_neighbor(g, fan[k], e, &other)) { sharp = 1; continue; }
			along = b3Cross(b3Normalize(b3Sub(t.vertices[(e + 1) % 3], t.vertices[e])), own);
			up = b3Dot(other, along);
			if (up < -0.0175f) return false;
			if (up > 0.0175f) sharp = 1;
		}
	}
	return sharp;
}
static void ground_query(const Ground *g, b3AABB box, b3MeshQueryFcn *f, void *to) {
	float k = 1.0f / g->cell;
	int i0 = cell((box.lowerBound.x - g->x) * k, 0, g->w), i1 = cell((box.upperBound.x - g->x) * k, -1, g->w - 2);
	int j0 = cell((box.lowerBound.z - g->z) * k, 0, g->d), j1 = cell((box.upperBound.z - g->z) * k, -1, g->d - 2);
	if (i0 > 0) i0--;
	if (j0 > 0) j0--;
	for (int j = j0; j <= j1; j++) {
		const float *a = g->at + j * g->w, *b = a + g->w;
		for (int i = i0; i <= i1; i++) {
			float low = b3MinFloat(a[i], b[i + 1]), high = b3MaxFloat(a[i], b[i + 1]);
			int at = 2 * (j * (g->w - 1) + i);
			b3Vec3 p, r;
			if (low < NONE_BELOW) continue;
			p = ground_point(g, i, j), r = ground_point(g, i + 1, j + 1);
			if (b[i] > NONE_BELOW && b3MinFloat(low, b[i]) <= box.upperBound.y && b3MaxFloat(high, b[i]) >= box.lowerBound.y) f(p, ground_point(g, i, j + 1), r, at, to);
			if (a[i + 1] > NONE_BELOW && b3MinFloat(low, a[i + 1]) <= box.upperBound.y && b3MaxFloat(high, a[i + 1]) >= box.lowerBound.y) f(p, r, ground_point(g, i + 1, j), at + 1, to);
		}
	}
}

/* Where a ray meets the front of a triangle: a part of the way, or FLT_MAX. */
static inline float meet(b3Vec3 from, b3Vec3 way, b3Vec3 a, b3Vec3 b, b3Vec3 c) {
	b3Vec3 p = b3Sub(b, a), q = b3Sub(c, a), n = b3Cross(p, q), s, r;
	float d = -b3Dot(way, n), t, u, v;
	if (!(d > 0)) return FLT_MAX;
	s = b3Sub(from, a);
	t = b3Dot(s, n);
	if (t < 0) return FLT_MAX;
	r = b3Cross(s, way);
	/* A little wider than the triangle: a ray never goes through between two of them. */
	u = b3Dot(q, r), v = -b3Dot(p, r);
	if (u < -1e-6f * d || v < -1e-6f * d || u + v > d * 1.000001f) return FLT_MAX;
	return t / d;
}
static b3CastOutput ground_ray(const Ground *g, const b3RayCastInput *in) {
	b3CastOutput out = { 0 };
	b3Vec3 way = in->translation, from = in->origin;
	float k = 1.0f / g->cell, px = (from.x - g->x) * k, pz = (from.z - g->z) * k, dx = way.x * k, dz = way.z * k, t = 0, end = in->maxFraction;
	float inv_dx = 0.0f, inv_dz = 0.0f, bias_x = 0.0f, bias_z = 0.0f;
	float size_x = (float)(g->w - 1), size_z = (float)(g->d - 1);
	int gx = dx > 0 ? 1 : -1, gz = dz > 0 ? 1 : -1, add_x = dx > 0 ? 1 : 0, add_z = dz > 0 ? 1 : 0, i, j;
	if (dx == 0.0f) {
		if (!(px >= 0.0f && px <= size_x)) return out;
	} else {
		inv_dx = 1.0f / dx;
		bias_x = -px * inv_dx;
		float a = bias_x, b = size_x * inv_dx + bias_x;
		t = b3MaxFloat(t, b3MinFloat(a, b));
		end = b3MinFloat(end, b3MaxFloat(a, b));
	}
	if (dz == 0.0f) {
		if (!(pz >= 0.0f && pz <= size_z)) return out;
	} else {
		inv_dz = 1.0f / dz;
		bias_z = -pz * inv_dz;
		float a = bias_z, b = size_z * inv_dz + bias_z;
		t = b3MaxFloat(t, b3MinFloat(a, b));
		end = b3MinFloat(end, b3MaxFloat(a, b));
	}
	if (!(t <= end)) return out;
	i = cell(px + dx * t, 0, g->w - 2), j = cell(pz + dz * t, 0, g->d - 2);
	while (i >= 0 && j >= 0 && i < g->w - 1 && j < g->d - 1) {
		/* Over or under a whole field of 8 by 8 cells: go to its end. */
		int bi = i >> 3, bj = j >> 3, field = bj * g->bw + bi;
		float ax = dx == 0.0f ? FLT_MAX : (float)(gx > 0 ? (bi + 1) << 3 : bi << 3) * inv_dx + bias_x;
		float az = dz == 0.0f ? FLT_MAX : (float)(gz > 0 ? (bj + 1) << 3 : bj << 3) * inv_dz + bias_z;
		float leave = b3MinFloat(ax, az), stop = b3MinFloat(leave, end), y0 = from.y + way.y * t, y1 = from.y + way.y * stop;
		if (b3MinFloat(y0, y1) > g->high[field] || b3MaxFloat(y0, y1) < g->low[field]) {
			if (!(leave < end)) return out;
			t = leave;
			if (ax <= az) i = gx > 0 ? (bi + 1) << 3 : (bi << 3) - 1, j = cell(pz + dz * t, bj << 3, (bj << 3) + 7);
			else j = gz > 0 ? (bj + 1) << 3 : (bj << 3) - 1, i = cell(px + dx * t, bi << 3, (bi << 3) + 7);
			if (j > g->d - 2) j = g->d - 2;
			if (i > g->w - 2) i = g->w - 2;
			continue;
		}
		for (;;) {
			float tx = dx == 0.0f ? FLT_MAX : (float)(i + add_x) * inv_dx + bias_x;
			float tz = dz == 0.0f ? FLT_MAX : (float)(j + add_z) * inv_dz + bias_z;
			float go = b3MinFloat(tx, tz);
			const float *a = g->at + j * g->w + i, *b = a + g->w;
			float a0 = a[0], a1 = a[1], b0 = b[0], b1 = b[1];
			float low = b3MinFloat(b3MinFloat(a0, a1), b3MinFloat(b0, b1)), high = b3MaxFloat(b3MaxFloat(a0, a1), b3MaxFloat(b0, b1));
			y1 = from.y + way.y * b3MinFloat(go, end), y0 = from.y + way.y * t;
			if (b3MinFloat(y0, y1) <= high + 0.001f && b3MaxFloat(y0, y1) >= low - 0.001f && a0 > NONE_BELOW && b1 > NONE_BELOW) {
				float x0 = g->x + (float)i * g->cell, x1 = x0 + g->cell;
				float z0 = g->z + (float)j * g->cell, z1 = z0 + g->cell;
				b3Vec3 v = { x0, a0, z0 }, r = { x1, b1, z1 }, q = { x0, b0, z1 }, s = { x1, a1, z0 };
				float m = b0 > NONE_BELOW ? meet(from, way, v, q, r) : FLT_MAX, n = a1 > NONE_BELOW ? meet(from, way, v, r, s) : FLT_MAX;
				if (m <= in->maxFraction || n <= in->maxFraction) {
					out.hit = true;
					out.fraction = b3MinFloat(m, n);
					out.triangleIndex = 2 * (j * (g->w - 1) + i) + (n < m);
					out.normal = b3Normalize(n < m ? b3Cross(b3Sub(r, v), b3Sub(s, v)) : b3Cross(b3Sub(q, v), b3Sub(r, v)));
					out.point = b3MulAdd(from, out.fraction, way);
					return out;
				}
			}
			if (!(go < end)) return out;
			t = b3MaxFloat(go, t);
			if (tx <= tz) i += gx; else j += gz;
			if (i >> 3 != bi || j >> 3 != bj) break;
		}
	}
	return out;
}

/* Both */

/* A shape that moves meets the sides that the query finds, piece by piece of its way. */
typedef struct { b3ShapeCastPairInput in; b3CastOutput best; b3Vec3 middle, way; } Cast;
static bool cast_one(b3Vec3 a, b3Vec3 b, b3Vec3 c, int index, void *to) {
	Cast *s = to;
	b3Vec3 n = b3Cross(b3Sub(b, a), b3Sub(c, a)), corners[3] = { b3Vec3_zero, b3Sub(b, a), b3Sub(c, a) };
	b3CastOutput out;
	/* From behind, and along it, nothing happens. */
	if (b3Dot(n, b3Sub(s->middle, a)) < 0 || b3Dot(n, s->way) >= 0) return true;
	s->in.proxyA = (b3ShapeProxy){ corners, 3, 0 };
	s->in.transform.p = b3Neg(a);
	s->in.maxFraction = s->best.fraction;
	out = b3ShapeCast(&s->in);
	if (out.hit && out.fraction < s->best.fraction) {
		s->best = out;
		s->best.point = b3Add(out.point, a);
		s->best.triangleIndex = index;
	}
	return true;
}
b3CastOutput b2d_grid_cast(const b3HeightFieldData *h, const b3ShapeCastInput *in) {
	b3AABB box = b3MakeAABB(in->proxy.points, in->proxy.count, in->proxy.radius);
	b3Vec3 half = b3AABB_Extents(box);
	float wide = b3MaxFloat(b3MaxFloat(half.x, half.y), half.z) * 2, size = h->grid == GRID_BLOCKS ? ((const Blocks *)h)->size : ((const Ground *)h)->cell;
	float far = b3Length(in->translation) * in->maxFraction, t0 = 0, t1 = in->maxFraction, piece = 2 * b3MaxFloat(size, wide), step;
	Cast s = { 0 };
	b3Vec3 low = b3Sub(b3Sub(h->aabb.lowerBound, half), (b3Vec3){ 0.05f, 0.05f, 0.05f }), high = b3Add(b3Add(h->aabb.upperBound, half), (b3Vec3){ 0.05f, 0.05f, 0.05f });
	s.middle = b3AABB_Center(box);
	s.way = in->translation;
	/* The part of the way in the box around the grid. */
	for (int n = 0; n < 3; n++) {
		float p = (&s.middle.x)[n], d = (&s.way.x)[n], a = (&low.x)[n], b = (&high.x)[n];
		if (d == 0) {
			if (!(p >= a && p <= b)) return s.best;
		} else {
			float q = (a - p) / d, r = (b - p) / d;
			t0 = b3MaxFloat(t0, b3MinFloat(q, r)), t1 = b3MinFloat(t1, b3MaxFloat(q, r));
		}
	}
	if (!(t0 <= t1)) return s.best;
	s.in.proxyB = in->proxy;
	s.in.transform = b3Transform_identity;
	s.in.translationB = in->translation;
	s.in.canEncroach = in->canEncroach;
	s.best.fraction = in->maxFraction;
	step = far > 0 ? piece / far * in->maxFraction : FLT_MAX;
	while (t0 <= t1) {
		float t = b3MinFloat(t0 + step, t1);
		b3Vec3 a = b3MulSV(t0, s.way), b = b3MulSV(t, s.way);
		b3AABB all = { b3Add(box.lowerBound, b3Min(a, b)), b3Add(box.upperBound, b3Max(a, b)) };
		b2d_grid_query(h, all, cast_one, &s);
		if ((s.best.hit && s.best.fraction <= t) || !(t < t1)) break;
		t0 = t;
	}
	if (!s.best.hit) s.best = (b3CastOutput){ 0 };
	return s.best;
}

typedef struct { b3DistanceInput in; bool found; } Near;
static bool near_one(b3Vec3 a, b3Vec3 b, b3Vec3 c, int index, void *to) {
	Near *s = to;
	b3Vec3 corners[3] = { a, b, c };
	b3SimplexCache cache = { 0 };
	(void)index;
	if (s->found) return false;
	s->in.proxyA = (b3ShapeProxy){ corners, 3, 0 };
	s->found = b3ShapeDistance(&s->in, &cache, NULL, 0).distance < 0.1f * B3_LINEAR_SLOP;
	return !s->found;
}
bool b2d_grid_overlap(const b3HeightFieldData *h, b3Transform at, const b3ShapeProxy *proxy) {
	b3Vec3 buffer[B3_MAX_SHAPE_CAST_POINTS];
	b3ShapeProxy own = b3MakeLocalProxy(proxy, at, buffer);
	b3AABB box = b3ComputeProxyAABB(&own);
	Near s = { 0 };
	if (h->grid == GRID_BLOCKS) {
		/* Blocks are full: something in the middle of them also touches them. */
		const Blocks *b = (const Blocks *)h;
		b3Vec3 m = b3MulSV(1.0f / b->size, own.points[0]);
		int x = cell(m.x - (float)b->x, -1, 16), y = cell(m.y - (float)b->y, -1, 16), z = cell(m.z - (float)b->z, -1, 16);
		if (block_at(b, x, y, z) && x >= 0 && x < 16 && y >= 0 && y < 16 && z >= 0 && z < 16) return true;
	}
	s.in.proxyB = own;
	s.in.transform = b3Transform_identity;
	s.in.useRadii = true;
	b2d_grid_query(h, box, near_one, &s);
	return s.found;
}

void b2d_grid_query(const b3HeightFieldData *h, b3AABB box, b3MeshQueryFcn *f, void *to) {
	if (h->grid == GRID_BLOCKS) block_query((const Blocks *)h, box, f, to);
	else ground_query((const Ground *)h, box, f, to);
}
b3Triangle b2d_grid_triangle(const b3HeightFieldData *h, int index) { return h->grid == GRID_BLOCKS ? block_triangle((const Blocks *)h, index) : ground_triangle((const Ground *)h, index); }
bool b2d_grid_neighbor(const b3HeightFieldData *h, int index, int edge, b3Vec3 *normal) {
	return h->grid == GRID_BLOCKS ? block_neighbor((const Blocks *)h, index, edge, normal) : ground_neighbor((const Ground *)h, index, edge, normal);
}
bool b2d_grid_convex(const b3HeightFieldData *h, int index, int corner) {
	b3Triangle t = b2d_grid_triangle(h, index);
	int id = corner == 0 ? t.i1 : corner == 1 ? t.i2 : t.i3;
	if (h->grid == GRID_BLOCKS) {
		int p[3] = { id % 17, id / 289, id / 17 % 17 }, only[3];
		return around((const Blocks *)h, p, only) == 1;
	}
	return ground_convex((const Ground *)h, id);
}
bool b2d_grid_cone(const b3HeightFieldData *h, int index, int corner, b3Vec3 way, float slack) {
	const Blocks *b = (const Blocks *)h;
	int c[3] = { index >> 4 & 15, index >> 12 & 15, index >> 8 & 15 }, p[3];
	corner_at(c, index >> 1 & 7, index & 1, corner, p);
	for (int k = 0; k < 8; k++) {
		int x = k & 1, y = k >> 1 & 1, z = k >> 2;
		if (block_at(b, p[0] - x, p[1] - y, p[2] - z) && ((x ? -way.x : way.x) > slack || (y ? -way.y : way.y) > slack || (z ? -way.z : way.z) > slack)) return false;
	}
	return true;
}
int b2d_grid_fan(const b3HeightFieldData *h, int corner, int to[6]) {
	/* Blocks answer in b2d_grid_cone. */
	if (h->grid == GRID_BLOCKS) return 0;
	return ground_fan((const Ground *)h, corner, to);
}
b3CastOutput b2d_grid_ray(const b3HeightFieldData *h, const b3RayCastInput *in) { return h->grid == GRID_BLOCKS ? block_ray((const Blocks *)h, in) : ground_ray((const Ground *)h, in); }

static void head(b3HeightFieldData *h, int kind, int w, int d) {
	h->version = B3_HEIGHT_FIELD_VERSION;
	h->hash = 1;
	h->grid = (uint8_t)kind;
	h->scale = b3Vec3_one;
	h->columnCount = w, h->rowCount = d;
}
void b2d_blocks_ready(Blocks *b) {
	float s = b->size;
	head(&b->base, GRID_BLOCKS, 257, 129);
	b->base.aabb.lowerBound = (b3Vec3){ (float)b->x * s, (float)b->y * s, (float)b->z * s };
	b->base.aabb.upperBound = (b3Vec3){ (float)(b->x + 16) * s, (float)(b->y + 16) * s, (float)(b->z + 16) * s };
}
void b2d_blocks_look(Blocks *b, int x, int y, int z) {
	unsigned long long bit = 1ull << coarse_bit(x, y, z);
	unsigned any = 0, all = ~0u;
	int bx = x & ~3, by = y & ~3, bz = z & ~3;
	for (int i = 1; i <= 4; i++) for (int j = 1; j <= 4; j++) {
		unsigned r = b->rows[by + i][bz + j];
		any |= r;
		all &= r;
	}
	b->coarse = (any >> (bx + 1) & 15) ? b->coarse | bit : b->coarse & ~bit;
	b->full = (all >> (bx + 1) & 15) == 15 ? b->full | bit : b->full & ~bit;
	/* Keep tight per-slice occupancy mask and [low_y, high_y] bounds for fast empty-sky skipping. */
	unsigned slice = 0;
	for (int j = 1; j <= 16; j++) slice |= b->rows[y + 1][j];
	if (slice & (0xFFFFu << 1)) b->y_mask |= (unsigned short)(1u << y);
	else b->y_mask &= (unsigned short)~(1u << y);
	if (b->y_mask) {
		b->low_y = (unsigned char)__builtin_ctz((unsigned)b->y_mask);
		b->high_y = (unsigned char)(32 - __builtin_clz((unsigned)b->y_mask));
	} else {
		b->low_y = 16;
		b->high_y = 0;
	}
}
/* The fields of 8 by 8 cells that touch these points, and the box around all. */
void b2d_ground_ready(Ground *g, int i0, int j0, int i1, int j1) {
	float low = FLT_MAX, high = -FLT_MAX;
	head(&g->base, GRID_GROUND, g->w, g->d);
	for (int bj = 0; bj < g->bd; bj++) for (int bi = 0; bi < g->bw; bi++) {
		int at = bj * g->bw + bi, i = bi << 3, j = bj << 3;
		if (i <= i1 && i + 8 >= i0 && j <= j1 && j + 8 >= j0) {
			float a = FLT_MAX, b = -FLT_MAX;
			for (int y = j; y <= j + 8 && y < g->d; y++) for (int x = i; x <= i + 8 && x < g->w; x++) {
				float v = g->at[y * g->w + x];
				if (v > NONE_BELOW) a = b3MinFloat(a, v), b = b3MaxFloat(b, v);
			}
			/* A little room, because the last digit of a long ray is not exact. */
			g->low[at] = a - 0.01f, g->high[at] = b + 0.01f;
		}
		low = b3MinFloat(low, g->low[at]), high = b3MaxFloat(high, g->high[at]);
	}
	if (low > high) low = high = 0;
	g->base.aabb.lowerBound = (b3Vec3){ g->x, low, g->z };
	g->base.aabb.upperBound = (b3Vec3){ g->x + (float)(g->w - 1) * g->cell, high, g->z + (float)(g->d - 1) * g->cell };
}
float b2d_ground_height(const Ground *g, float x, float z) {
	float u = (x - g->x) / g->cell, v = (z - g->z) / g->cell;
	int i = cell(u, 0, g->w - 2), j = cell(v, 0, g->d - 2);
	const float *a = g->at + j * g->w + i, *b = a + g->w;
	u -= (float)i, v -= (float)j;
	if (!(u >= 0 && v >= 0 && u <= 1 && v <= 1) || a[0] < NONE_BELOW || b[1] < NONE_BELOW || (v >= u ? b[0] : a[1]) < NONE_BELOW) return -1e9f;
	return v >= u ? a[0] + (b[0] - a[0]) * v + (b[1] - b[0]) * u : a[0] + (a[1] - a[0]) * u + (b[1] - a[1]) * v;
}
