/* Many things in a scene in 3D: which of them the camera sees, and what the graphics card needs to draw them. Eight at a time. */
#include <SDL3/SDL.h>
#include <math.h>
#include <stdint.h>
#include <string.h>
#ifdef __x86_64__
#include <immintrin.h>
#endif

typedef float F8 __attribute__((vector_size(32)));
typedef int I8 __attribute__((vector_size(32)));
typedef float V4 __attribute__((vector_size(16)));
#define MIX __builtin_shufflevector
#define ALL(v) ((F8){v, v, v, v, v, v, v, v})
#define ALLI(v) ((I8){(int)(v), (int)(v), (int)(v), (int)(v), (int)(v), (int)(v), (int)(v), (int)(v)})
#define PICK(k, a, b) ((F8)(((k) & (I8)(a)) | (~(k) & (I8)(b))))
#define LARGER(a, b) PICK((a) > (b), a, b)
#define SMALLER(a, b) PICK((a) < (b), a, b)

/* These are the same in src/scene.blood. The six walls of a view have two more that let everything through. */
typedef struct { float x[8], y[8], z[8], w[8]; } Walls;
/* The view of the camera, and the first `maps` of the others: each shadow map has one. */
#define MAPS 24
typedef struct { Walls picture, map[MAPS]; float eye[3]; unsigned maps; } View;
typedef struct { float v[12]; } Place;
typedef struct { unsigned color, look, part0, part1; } Skin;
typedef struct { float at[3], size, angle; unsigned tint; } Spot3;
typedef struct { float row[12]; Skin skin; float far, reach; } Put;

static inline unsigned tinted(unsigned a, unsigned b) {
	unsigned to = 0;
	if (a == 0xFFFFFFFFu) return b;
	if (b == 0xFFFFFFFFu) return a;
	for (int k = 0; k < 32; k += 8) to |= (((a >> k & 255) * (b >> k & 255) + 127) / 255) << k;
	return to;
}

/* native/hide.c: whether a box is completely behind solid ones. */
int b2d_hidden(const float *middle, const float *half);
int b2d_hidden_ball(const float *middle, float reach);
/* Not 0 while a scene has boxes that hide things. A scene without them pays for one look at this number. */
extern int b2d_hides;
#define HIDDEN(m, h) (__builtin_expect(b2d_hides, 0) && b2d_hidden(m, h))

#define IN(name) name##_any
#include "many.h"
#undef IN
#ifdef __x86_64__
/* 256-entry branchless compaction table: for any 8-bit visibility mask, lists the set bit indices first for `vpermd`/`vpermps`. */
static int compress_lut[256][8] __attribute__((aligned(32)));
static const int tail_keep[9][8] __attribute__((aligned(32))) = {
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
static void init_compress_lut(void) {
	for (int m = 0; m < 256; m++) {
		int p = 0;
		for (int k = 0; k < 8; k++) if (m >> k & 1) compress_lut[m][p++] = k;
		while (p < 8) compress_lut[m][p++] = 0;
	}
}
#define IN(name) name##_wide
#define WIDE
#ifdef __clang__
#pragma clang attribute push(__attribute__((target("avx2,fma"))), apply_to = function)
#else
#pragma GCC push_options
#pragma GCC target("avx2,fma")
#endif
#include "many.h"
#ifdef __clang__
#pragma clang attribute pop
#else
#pragma GCC pop_options
#endif
#undef IN
#undef WIDE
static int wide(void) {
	static int is = -1;
	if (is < 0) {
		is = __builtin_cpu_supports("avx2") && __builtin_cpu_supports("fma");
		if (is) init_compress_lut();
	}
	return is;
}
#define BEST(name, ...) (wide() ? name##_wide(__VA_ARGS__) : name##_any(__VA_ARGS__))
#else
#define BEST(name, ...) name##_any(__VA_ARGS__)
#endif

/* Lists that stay from call to call: they only grow. */
static unsigned *lists[4];
static unsigned long lists_room[4];
static unsigned *list(int k, unsigned long n) {
	if (n > lists_room[k]) {
		unsigned long more = n + n / 2 + 1024;
		unsigned *new = SDL_realloc(lists[k], more * 4);
		if (!new) return 0;
		lists[k] = new;
		lists_room[k] = more;
	}
	return lists[k];
}

/* How many copies one view sees: 0 is the camera, and the others are shadow maps. b2d_crowd_lay then writes their records. */
unsigned b2d_crowd(const View *v, unsigned which, const Place *p, unsigned long n, const float *box, float *near) {
	unsigned *a = list(0, n + 8), got;
	float low = 1e30f;
	if (!a || !n || which > v->maps) return 0;
	got = BEST(sift, which ? &v->map[which - 1] : &v->picture, v->eye, p, 0, n, box, a, &low);
	if (!which && b2d_hides) {
		/* Of those in the picture, the ones behind solid things go too. A ball around each copy is good enough. */
		const float reach = sqrtf(box[3] * box[3] + box[4] * box[4] + box[5] * box[5]) + sqrtf(box[0] * box[0] + box[1] * box[1] + box[2] * box[2]);
		unsigned kept = 0;
		for (unsigned i = 0; i < got; i++) {
			const float *q = p[a[i]].v;
			float k = reach * q[7] * fmaxf(fabsf(q[8]), fmaxf(fabsf(q[9]), fabsf(q[10])));
			if (!b2d_hidden_ball(q, k)) a[kept++] = a[i];
		}
		got = kept;
	}
	*near = low < 1e30f ? sqrtf(low) : 0;
	return got;
}
void b2d_crowd_lay(uint64_t to, const Place *p, size_t n, const Skin *s, uint64_t many) {
	(void)n;
	BEST(lay, (float *)(uintptr_t)to, p, lists[0], (unsigned long)many, s, 1);
#ifdef __x86_64__
	_mm_sfence();
#endif
}

/* Which views see a box: bit 0 is the camera, and bit 1 is the first shadow map. */
unsigned b2d_sees(const View *v, const float *box) {
	unsigned to = BEST(touches, &v->picture, box, box + 3) != 0 && !HIDDEN(box, box + 3);
	for (unsigned k = 0; k < v->maps; k++) if (BEST(touches, &v->map[k], box, box + 3)) to |= 2u << k;
	return to;
}
/* How much of a box one view sees, as `touches` says. */
unsigned b2d_holds(const View *v, unsigned which, const float *box) {
	unsigned to = BEST(touches, which ? &v->map[which - 1] : &v->picture, box, box + 3);
	if (!to || which || !b2d_hides) return to;
	/* Not all of the copies in a box are behind something, so look at the smaller boxes in it too. */
	return b2d_hidden(box, box + 3) ? 0 : 1;
}

unsigned b2d_put3(const View *v, const Place *p, const float *box, const Skin *s, Put *o) { return BEST(put3, v, p, box, s, o); }
unsigned b2d_put3_matrix(const View *v, const float *m, unsigned tint, const float *box, const Skin *s, Put *o) { return BEST(put3_matrix, v, m, tint, box, s, o); }

/* Records in the order of a list. */
void b2d_lay(uint64_t to, const float *from, size_t all, const unsigned *order, size_t n) {
	(void)all;
	BEST(copy_records, (float *)(uintptr_t)to, from, order, n);
#ifdef __x86_64__
	_mm_sfence();
#endif
}
void b2d_fill(uint64_t to, const void *from, uint64_t n) { memcpy((void *)(uintptr_t)to, from, (size_t)n); }

/* Sort numbers of 64 bits, and tell where each one was. Packs active bit-runs into up-to-12-bit L1-resident radix passes
   (skipping constant bit gaps), builds all histograms in one pass, reads directly from `keys` on pass 0, and skips writing keys on the last pass. */
void b2d_sort(const uint64_t *keys, size_t n, unsigned *order, size_t room) {
	uint64_t same = 0, first;
	(void)room;
	if (!n) return;
	if (n <= 48) {
		order[0] = 0;
		for (size_t i = 1; i < n; i++) {
			uint64_t kv = keys[i]; size_t k = i;
			for (; k > 0 && keys[order[k - 1]] > kv; k--) order[k] = order[k - 1];
			order[k] = (unsigned)i;
		}
		return;
	}
	first = keys[0];
	for (size_t i = 1; i < n; i++) same |= keys[i] ^ first;
	if (!same) {
		for (size_t i = 0; i < n; i++) order[i] = (unsigned)i;
		return;
	}
	int max_w = n >= 4096 ? 12 : n >= 1024 ? 10 : 8;
	unsigned hist_buf[8192];
	unsigned *hist[8];
	int shifts[8], buckets[8], np = 0, used = 0;
	uint64_t masks[8], rem = same;
	while (rem) {
		int lo = __builtin_ctzll(rem);
		int w = max_w;
		if (lo + w > 64) w = 64 - lo;
		uint64_t win = (rem >> lo) & (w == 64 ? ~0ULL : ((1ULL << w) - 1ULL));
		w = 64 - __builtin_clzll(win);
		while (w > 8 && used + (1 << w) > 8192 - 2048) w--;
		win = (rem >> lo) & ((1ULL << w) - 1ULL);
		w = 64 - __builtin_clzll(win);
		int b = 1 << w;
		hist[np] = hist_buf + used;
		buckets[np] = b;
		shifts[np] = lo;
		masks[np] = (uint64_t)(b - 1);
		used += b;
		np++;
		rem &= ~(((1ULL << w) - 1ULL) << lo);
	}
	memset(hist_buf, 0, (size_t)used * sizeof(unsigned));
	if (np == 1) {
		int s0 = shifts[0], b0 = buckets[0];
		uint64_t m0 = masks[0];
		unsigned *h0 = hist[0], sum = 0;
		for (size_t i = 0; i < n; i++) h0[(keys[i] >> s0) & m0]++;
		for (int k = 0; k < b0; k++) { unsigned c = h0[k]; h0[k] = sum; sum += c; }
		for (size_t i = 0; i < n; i++) order[h0[(keys[i] >> s0) & m0]++] = (unsigned)i;
		return;
	}
	if (np == 2) {
		int s0 = shifts[0], s1 = shifts[1];
		uint64_t m0 = masks[0], m1 = masks[1];
		unsigned *h0 = hist[0], *h1 = hist[1];
		for (size_t i = 0; i < n; i++) { uint64_t v = keys[i]; h0[(v >> s0) & m0]++; h1[(v >> s1) & m1]++; }
	} else if (np == 3) {
		int s0 = shifts[0], s1 = shifts[1], s2 = shifts[2];
		uint64_t m0 = masks[0], m1 = masks[1], m2 = masks[2];
		unsigned *h0 = hist[0], *h1 = hist[1], *h2 = hist[2];
		for (size_t i = 0; i < n; i++) { uint64_t v = keys[i]; h0[(v >> s0) & m0]++; h1[(v >> s1) & m1]++; h2[(v >> s2) & m2]++; }
	} else if (np == 4) {
		int s0 = shifts[0], s1 = shifts[1], s2 = shifts[2], s3 = shifts[3];
		uint64_t m0 = masks[0], m1 = masks[1], m2 = masks[2], m3 = masks[3];
		unsigned *h0 = hist[0], *h1 = hist[1], *h2 = hist[2], *h3 = hist[3];
		for (size_t i = 0; i < n; i++) { uint64_t v = keys[i]; h0[(v >> s0) & m0]++; h1[(v >> s1) & m1]++; h2[(v >> s2) & m2]++; h3[(v >> s3) & m3]++; }
	} else {
		for (size_t i = 0; i < n; i++) {
			uint64_t v = keys[i];
			for (int pi = 0; pi < np; pi++) hist[pi][(v >> shifts[pi]) & masks[pi]]++;
		}
	}
	for (int pi = 0; pi < np; pi++) {
		unsigned *h = hist[pi], sum = 0;
		int b = buckets[pi];
		for (int k = 0; k < b; k++) { unsigned c = h[k]; h[k] = sum; sum += c; }
	}
	/* Allocate scratch: two key arrays (if np > 2) and one index array. */
	uint64_t *a = (uint64_t *)list(2, n * (np > 2 ? 5 : 3) + 2);
	if (!a) return;
	uint64_t *b = np > 2 ? a + n : 0;
	unsigned *y = (unsigned *)(np > 2 ? b + n : a + n);
	unsigned *dst_idx = (np & 1) ? order : y;
	unsigned *src_idx = (np & 1) ? y : order;
	/* Pass 0: read directly from `keys`, indices are implicitly 0..n-1. */
	{
		int shift = shifts[0];
		uint64_t mask = masks[0];
		unsigned *h = hist[0];
		for (size_t i = 0; i < n; i++) {
			uint64_t v = keys[i];
			unsigned to = h[(v >> shift) & mask]++;
			a[to] = v;
			dst_idx[to] = (unsigned)i;
		}
	}
	uint64_t *src_k = a, *dst_k = b;
	{ unsigned *t = src_idx; src_idx = dst_idx; dst_idx = t; }
	/* Middle passes: scatter both keys and indices. */
	for (int pi = 1; pi < np - 1; pi++) {
		int shift = shifts[pi];
		uint64_t mask = masks[pi];
		unsigned *h = hist[pi];
		for (size_t i = 0; i < n; i++) {
			uint64_t v = src_k[i];
			unsigned to = h[(v >> shift) & mask]++;
			dst_k[to] = v;
			dst_idx[to] = src_idx[i];
		}
		{ uint64_t *t = src_k; src_k = dst_k; dst_k = t; }
		{ unsigned *t = src_idx; src_idx = dst_idx; dst_idx = t; }
	}
	/* Final pass: write only indices straight into `order`. */
	{
		int shift = shifts[np - 1];
		uint64_t mask = masks[np - 1];
		unsigned *h = hist[np - 1];
		for (size_t i = 0; i < n; i++) order[h[(src_k[i] >> shift) & mask]++] = src_idx[i];
	}
}

/* Which pictures that look at the camera it sees. With `sorted`, the far ones come first. Returns how many, and the least and the largest distance. */
unsigned b2d_spots3(const View *v, const float *way, const Spot3 *p, unsigned long n, float reach, int sorted, float *low, float *high) {
	unsigned *a = list(0, n + 8), *b = list(1, n + 8), count;
	float *far = (float *)list(3, n + 8);
	*low = 1e30f;
	*high = 0;
	if (!a || !b || !far) return 0;
	count = BEST(spots, &v->picture, v->eye, way, p, n, reach, a, far, low, high);
	if (!sorted || count < 2 || !(*high > *low)) return count;
	/* 65,536 steps from far to near are finer than anybody sees. */
	{
		unsigned first[256] = {0}, second[256] = {0}, s = 0, t = 0;
		unsigned *key = (unsigned *)far;
		float k = 65535.0f / (*high - *low), h = *high;
		for (unsigned i = 0; i < count; i++) {
			float qf = (h - far[i]) * k;
			unsigned q = qf <= 0.0f ? 0u : qf >= 65535.0f ? 65535u : (unsigned)qf;
			key[i] = q;
			first[q & 255]++;
			second[q >> 8]++;
		}
		for (int i = 0; i < 256; i++) { unsigned c = first[i]; first[i] = s; s += c; c = second[i]; second[i] = t; t += c; }
		uint64_t *both = (uint64_t *)list(2, (unsigned long)count * 2 + 2);
		if (!both) return count;
		for (unsigned i = 0; i < count; i++) both[first[key[i] & 255]++] = (uint64_t)key[i] << 32 | a[i];
		for (unsigned i = 0; i < count; i++) b[second[both[i] >> 40 & 255]++] = (unsigned)both[i];
		/* Swap list pointers instead of copying `count * 4` bytes back into `a`. */
		lists[0] = b; lists[1] = a;
		{ unsigned long r = lists_room[0]; lists_room[0] = lists_room[1]; lists_room[1] = r; }
	}
	return count;
}
void b2d_spots3_lay(uint64_t to, const Spot3 *p, size_t n, uint64_t many) {
	Spot3 *out = (Spot3 *)(uintptr_t)to;
	const unsigned *idx = lists[0];
	(void)n;
	for (size_t i = 0; i < (size_t)many; i++) out[i] = p[idx[i]];
}

/* The skeletons of figures. A matrix has four columns with four numbers each. */
typedef float Four __attribute__((vector_size(16)));
typedef int Four_i __attribute__((vector_size(16)));
typedef struct { float at[3], turn[4], size[3]; } Limb;
typedef struct { unsigned up, all; Limb rest; } Joint;
typedef struct { unsigned joint; float back[16]; } Bone;

static inline Four four(const float *p) { Four v; memcpy(&v, p, 16); return v; }
static inline Four all4(float k) { return (Four){k, k, k, k}; }
/* A direction through a matrix. */
static inline Four way4(const Four m[4], float x, float y, float z) { return m[0] * all4(x) + m[1] * all4(y) + m[2] * all4(z); }

/* The matrices of all parts of a figure: each part stands in the part that holds it, which comes before it. */
void b2d_limbs(const Limb *l, unsigned long n, const Joint *j, unsigned long joints, float *out, unsigned long room) {
	if (joints < n) n = joints;
	if (room < n) n = room;
	for (unsigned long i = 0; i < n; i++, l++, out += 16) {
		float x = l->turn[0], y = l->turn[1], z = l->turn[2], w = l->turn[3];
		float sx = l->size[0], sy = l->size[1], sz = l->size[2];
		Four a = {(1 - 2 * (y * y + z * z)) * sx, 2 * (x * y + w * z) * sx, 2 * (x * z - w * y) * sx, 0};
		Four b = {2 * (x * y - w * z) * sy, (1 - 2 * (x * x + z * z)) * sy, 2 * (y * z + w * x) * sy, 0};
		Four c = {2 * (x * z + w * y) * sz, 2 * (y * z - w * x) * sz, (1 - 2 * (x * x + y * y)) * sz, 0};
		Four d = {l->at[0], l->at[1], l->at[2], 1};
		if (j[i].up < i) {
			const float *up = out - 16 * (i - j[i].up);
			Four m[4] = {four(up), four(up + 4), four(up + 8), four(up + 12)};
			a = way4(m, a[0], a[1], a[2]);
			b = way4(m, b[0], b[1], b[2]);
			c = way4(m, c[0], c[1], c[2]);
			d = way4(m, d[0], d[1], d[2]) + m[3];
		}
		memcpy(out, &a, 16); memcpy(out + 4, &b, 16); memcpy(out + 8, &c, 16); memcpy(out + 12, &d, 16);
	}
}
/* The box around the bones of a skin: is it in the picture or in the shadow map? `far` gets the distance to its middle and its reach. */
unsigned b2d_skeleton(const View *v, const float *to, const Bone *b, unsigned long n, const float *limbs, float thick, float *far, float *reach) {
	Four m[4] = {four(to), four(to + 4), four(to + 8), four(to + 12)};
	Four low = all4(1e30f), high = all4(-1e30f);
	float box[6], size = sqrtf(to[0] * to[0] + to[1] * to[1] + to[2] * to[2]), x, y, z;
	if (!n) return 0;
	for (unsigned long i = 0; i < n; i++) {
		const float *at = limbs + b[i].joint * 16ul + 12;
		Four p = way4(m, at[0], at[1], at[2]) + m[3];
		Four_i less = low < p, more = high > p;
		low = (Four)(((Four_i)low & less) | ((Four_i)p & ~less));
		high = (Four)(((Four_i)high & more) | ((Four_i)p & ~more));
	}
	for (int k = 0; k < 3; k++) {
		box[k] = (low[k] + high[k]) * 0.5f;
		box[k + 3] = (high[k] - low[k]) * 0.5f + thick * size;
	}
	x = box[0] - v->eye[0]; y = box[1] - v->eye[1]; z = box[2] - v->eye[2];
	*far = sqrtf(x * x + y * y + z * z);
	*reach = sqrtf(box[3] * box[3] + box[4] * box[4] + box[5] * box[5]);
	return b2d_sees(v, box);
}
/* What the graphics card needs of each bone: how it moved since the rest, in three rows. */
void b2d_bones(const Bone *b, unsigned long n, const float *limbs, float *out) {
	for (; n; n--, b++, out += 12) {
		const float *l = limbs + b->joint * 16ul, *k = b->back;
		Four m[4] = {four(l), four(l + 4), four(l + 8), four(l + 12)};
		Four x = way4(m, k[0], k[1], k[2]), y = way4(m, k[4], k[5], k[6]), z = way4(m, k[8], k[9], k[10]), at = way4(m, k[12], k[13], k[14]) + m[3];
		Four a = __builtin_shufflevector(x, y, 0, 4, 1, 5), c = __builtin_shufflevector(z, at, 0, 4, 1, 5);
		Four d = __builtin_shufflevector(x, y, 2, 6, 3, 7), e = __builtin_shufflevector(z, at, 2, 6, 3, 7);
		Four r0 = __builtin_shufflevector(a, c, 0, 1, 4, 5), r1 = __builtin_shufflevector(a, c, 2, 3, 6, 7), r2 = __builtin_shufflevector(d, e, 0, 1, 4, 5);
		memcpy(out, &r0, 16); memcpy(out + 4, &r1, 16); memcpy(out + 8, &r2, 16);
	}
}
