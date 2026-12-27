/* Many things in a scene in 3D: which of them the camera sees, and what the graphics card needs to draw them. Eight at a time. */
#include <SDL3/SDL.h>
#include <math.h>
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
	if (is < 0) is = __builtin_cpu_supports("avx2") && __builtin_cpu_supports("fma");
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
void b2d_crowd_lay(unsigned long to, const Place *p, unsigned long n, const Skin *s, unsigned long many) {
	(void)n;
	BEST(lay, (float *)to, p, lists[0], many, s, 1);
#ifdef __x86_64__
	_mm_sfence();
#endif
}

/* 0: the box is outside of these walls. 1: a part of it is inside. 2: all of it is. */
static unsigned touches(const Walls *w, const float *c, const float *h) {
	F8 x, y, z, d;
	memcpy(&x, w->x, 32); memcpy(&y, w->y, 32); memcpy(&z, w->z, 32); memcpy(&d, w->w, 32);
	F8 at = x * c[0] + y * c[1] + z * c[2] + d;
	F8 r = LARGER(x, -x) * h[0] + LARGER(y, -y) * h[1] + LARGER(z, -z) * h[2];
	I8 out = at < -r, cut = at < r;
	unsigned long a[4], b[4];
	memcpy(a, &out, 32);
	memcpy(b, &cut, 32);
	if (a[0] | a[1] | a[2] | a[3]) return 0;
	return b[0] | b[1] | b[2] | b[3] ? 1 : 2;
}
/* Which views see a box: bit 0 is the camera, and bit 1 is the first shadow map. */
unsigned b2d_sees(const View *v, const float *box) {
	unsigned to = touches(&v->picture, box, box + 3) != 0 && !HIDDEN(box, box + 3);
	for (unsigned k = 0; k < v->maps; k++) if (touches(&v->map[k], box, box + 3)) to |= 2u << k;
	return to;
}
/* How much of a box one view sees, as `touches` says. */
unsigned b2d_holds(const View *v, unsigned which, const float *box) {
	unsigned to = touches(which ? &v->map[which - 1] : &v->picture, box, box + 3);
	if (!to || which || !b2d_hides) return to;
	/* Not all of the copies in a box are behind something, so look at the smaller boxes in it too. */
	return b2d_hidden(box, box + 3) ? 0 : 1;
}

/* One copy with its matrix, row by row. Returns what it matters for, as b2d_sees does. */
static unsigned seen_by(const Walls *w, const float *r, const float *c, const float *h) {
	F8 x, y, z, d;
	memcpy(&x, w->x, 32); memcpy(&y, w->y, 32); memcpy(&z, w->z, 32); memcpy(&d, w->w, 32);
	F8 a = (x * r[0] + y * r[4] + z * r[8]) * h[0], b = (x * r[1] + y * r[5] + z * r[9]) * h[1], k = (x * r[2] + y * r[6] + z * r[10]) * h[2];
	I8 out = x * c[0] + y * c[1] + z * c[2] + d < -(LARGER(a, -a) + LARGER(b, -b) + LARGER(k, -k));
	unsigned long q[4];
	memcpy(q, &out, 32);
	return !(q[0] | q[1] | q[2] | q[3]);
}
static unsigned judge(const View *v, const float *box, Put *o) {
	const float *r = o->row, *m = box, *h = box + 3;
	float c[3], ax, ay, az;
	for (int i = 0; i < 3; i++) c[i] = r[i * 4] * m[0] + r[i * 4 + 1] * m[1] + r[i * 4 + 2] * m[2] + r[i * 4 + 3];
	unsigned seen = seen_by(&v->picture, r, c, h);
	if (seen && __builtin_expect(b2d_hides, 0)) {
		float wide[3];
		for (int i = 0; i < 3; i++) wide[i] = fabsf(r[i * 4]) * h[0] + fabsf(r[i * 4 + 1]) * h[1] + fabsf(r[i * 4 + 2]) * h[2];
		if (b2d_hidden(c, wide)) seen = 0;
	}
	for (unsigned k = 0; k < v->maps; k++) seen |= seen_by(&v->map[k], r, c, h) << (k + 1);
	if (!seen) return 0;
	ax = c[0] - v->eye[0]; ay = c[1] - v->eye[1]; az = c[2] - v->eye[2];
	o->far = sqrtf(ax * ax + ay * ay + az * az);
	/* How far a corner can be from the middle: the three sides are not longer than this. */
	ax = 0;
	for (int i = 0; i < 3; i++) ax += (r[i] * r[i] + r[i + 4] * r[i + 4] + r[i + 8] * r[i + 8]) * h[i] * h[i];
	o->reach = sqrtf(ax);
	return seen;
}
unsigned b2d_put3(const View *v, const Place *p, const float *box, const Skin *s, Put *o) {
	const float *q = p->v + 3, *t = p->v + 8;
	float x2 = q[0] + q[0], y2 = q[1] + q[1], z2 = q[2] + q[2];
	float xx = q[0] * x2, yy = q[1] * y2, zz = q[2] * z2, xy = q[0] * y2, xz = q[0] * z2, yz = q[1] * z2, wx = q[3] * x2, wy = q[3] * y2, wz = q[3] * z2;
	float sx = p->v[7] * t[0], sy = p->v[7] * t[1], sz = p->v[7] * t[2];
	float *r = o->row;
	unsigned tint;
	r[0] = (1 - yy - zz) * sx; r[1] = (xy - wz) * sy; r[2] = (xz + wy) * sz; r[3] = p->v[0];
	r[4] = (xy + wz) * sx; r[5] = (1 - xx - zz) * sy; r[6] = (yz - wx) * sz; r[7] = p->v[1];
	r[8] = (xz - wy) * sx; r[9] = (yz + wx) * sy; r[10] = (1 - xx - yy) * sz; r[11] = p->v[2];
	memcpy(&tint, p->v + 11, 4);
	o->skin = *s;
	o->skin.color = tinted(s->color, tint);
	return judge(v, box, o);
}
/* The same from a matrix, column by column. */
unsigned b2d_put3_matrix(const View *v, const float *m, unsigned tint, const float *box, const Skin *s, Put *o) {
	for (int i = 0; i < 3; i++) for (int k = 0; k < 4; k++) o->row[i * 4 + k] = m[k * 4 + i];
	o->skin = *s;
	o->skin.color = tinted(s->color, tint);
	return judge(v, box, o);
}

/* Records in the order of a list. */
void b2d_lay(unsigned long to, const float *from, unsigned long all, const unsigned *order, unsigned long n) {
	float *out = (float *)to;
	(void)all;
	for (unsigned long i = 0; i < n; i++, out += 16) {
		const float *r = from + order[i] * 16ul;
#ifdef __x86_64__
		for (int k = 0; k < 16; k += 4) _mm_stream_ps(out + k, _mm_loadu_ps(r + k));
#else
		memcpy(out, r, 64);
#endif
	}
#ifdef __x86_64__
	_mm_sfence();
#endif
}
void b2d_fill(unsigned long to, const void *from, unsigned long n) { memcpy((void *)to, from, n); }

/* Sort numbers of 64 bits, and tell where each one was. It goes over 8 bits at a time, and leaves out bits that are the same for all. */
void b2d_sort(const unsigned long *keys, unsigned long n, unsigned *order, unsigned long room) {
	unsigned long same = 0, first;
	unsigned long *a, *b;
	unsigned *x = order, *y;
	(void)room;
	if (!n) return;
	first = keys[0];
	for (unsigned long i = 0; i < n; i++) { order[i] = (unsigned)i; same |= keys[i] ^ first; }
	if (!same) return;
	if (n <= 48) {
		for (unsigned long i = 1; i < n; i++) {
			unsigned v = order[i];
			unsigned long k = i;
			for (; k > 0 && keys[order[k - 1]] > keys[v]; k--) order[k] = order[k - 1];
			order[k] = v;
		}
		return;
	}
	a = (unsigned long *)list(2, n * 5 + 2);
	if (!a) return;
	b = a + n;
	y = (unsigned *)(b + n);
	memcpy(a, keys, n * 8);
	for (int shift = 0; shift < 64; shift += 8) {
		unsigned count[256] = {0}, sum = 0;
		if (!(same >> shift & 255)) continue;
		for (unsigned long i = 0; i < n; i++) count[a[i] >> shift & 255]++;
		for (int k = 0; k < 256; k++) { unsigned c = count[k]; count[k] = sum; sum += c; }
		for (unsigned long i = 0; i < n; i++) {
			unsigned to = count[a[i] >> shift & 255]++;
			b[to] = a[i];
			y[to] = x[i];
		}
		{ unsigned long *t = a; a = b; b = t; }
		{ unsigned *t = x; x = y; y = t; }
	}
	if (x != order) memcpy(order, x, n * 4);
}

/* Which pictures that look at the camera it sees. With `sorted`, the far ones come first. Returns how many, and the least and the largest distance. */
unsigned b2d_spots3(const View *v, const float *way, const Spot3 *p, unsigned long n, float reach, int sorted, float *low, float *high) {
	unsigned *a = list(0, n + 8), *b = list(1, n + 8), count;
	float *far = (float *)list(3, n + 8);
	*low = 1e30f;
	*high = 0;
	if (!a || !b || !far) return 0;
	count = BEST(spots, &v->picture, v->eye, way, p, n, reach, a, far);
	for (unsigned i = 0; i < count; i++) { if (far[i] < *low) *low = far[i]; if (far[i] > *high) *high = far[i]; }
	if (!sorted || count < 2 || !(*high > *low)) return count;
	/* 65,536 steps from far to near are finer than anybody sees. */
	{
		unsigned first[256] = {0}, second[256] = {0}, s = 0, t = 0;
		unsigned *key = (unsigned *)far;
		float k = 65535.0f / (*high - *low), h = *high;
		for (unsigned i = 0; i < count; i++) {
			unsigned q = (unsigned)((h - far[i]) * k);
			key[i] = q > 65535 ? 65535 : q;
			first[key[i] & 255]++;
			second[key[i] >> 8]++;
		}
		for (int i = 0; i < 256; i++) { unsigned c = first[i]; first[i] = s; s += c; c = second[i]; second[i] = t; t += c; }
		/* The key goes along in the upper half: 65,536 pictures or fewer fit into one number. */
		unsigned long *both = (unsigned long *)list(2, (unsigned long)count * 2 + 2);
		if (!both) return count;
		for (unsigned i = 0; i < count; i++) both[first[key[i] & 255]++] = (unsigned long)key[i] << 32 | a[i];
		for (unsigned i = 0; i < count; i++) b[second[both[i] >> 40 & 255]++] = (unsigned)both[i];
		memcpy(a, b, count * 4ul);
	}
	return count;
}
void b2d_spots3_lay(unsigned long to, const Spot3 *p, unsigned long n, unsigned long many) {
	Spot3 *out = (Spot3 *)to;
	(void)n;
	for (unsigned long i = 0; i < many; i++) out[i] = p[lists[0][i]];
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
