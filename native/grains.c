/* Particles in 3D: a step for all of them, and the pictures that show them. */
#include <math.h>
#include <stdint.h>
#include <string.h>
#ifdef __x86_64__
#include <immintrin.h>
#endif

/* These are the same in src/grains.blood. */
typedef struct { float at[3], age, speed[3], pace, angle, spin, size; } Grain;
typedef struct { float pull[3], drag, floor, bounce, size, size_end, size_middle, color[4], color_end[4]; unsigned has_floor; } Rules;
typedef struct { float at[3], size, angle; unsigned tint; } Spot;

static inline unsigned pack_rgba(float r, float g, float b, float a) {
	r = r < 0.0f ? 0.0f : r > 1.0f ? 1.0f : r;
	g = g < 0.0f ? 0.0f : g > 1.0f ? 1.0f : g;
	b = b < 0.0f ? 0.0f : b > 1.0f ? 1.0f : b;
	a = a < 0.0f ? 0.0f : a > 1.0f ? 1.0f : a;
	return (unsigned)(r * 255.0f + 0.5f) | ((unsigned)(g * 255.0f + 0.5f) << 8) | ((unsigned)(b * 255.0f + 0.5f) << 16) | ((unsigned)(a * 255.0f + 0.5f) << 24);
}

static unsigned long grains_any(Grain *restrict g, unsigned long n, const Rules *r, float dt, Spot *restrict to) {
	const float slow = 1.0f / (1.0f + r->drag * dt), px = r->pull[0] * dt, py = r->pull[1] * dt, pz = r->pull[2] * dt;
	const float s0 = r->size, ds0 = (r->size_middle - r->size) * 2.0f, sm = r->size_middle, ds1 = (r->size_end - r->size_middle) * 2.0f;
	const float cr = r->color[0], cg = r->color[1], cb = r->color[2], ca = r->color[3];
	const float dr = r->color_end[0] - cr, dg = r->color_end[1] - cg, db = r->color_end[2] - cb, da = r->color_end[3] - ca;
	const int same_color = dr == 0.0f && dg == 0.0f && db == 0.0f && da == 0.0f;
	const unsigned flat_color = same_color ? pack_rgba(cr, cg, cb, ca) : 0;
	const int has_floor = r->has_floor != 0;
	const float floor_y = r->floor, nbounce = -r->bounce;
	unsigned long left = 0;
	for (unsigned long i = 0; i < n; i++) {
		Grain q = g[i];
		q.age += q.pace * dt;
		if (q.age >= 1.0f) continue;
		q.speed[0] = (q.speed[0] + px) * slow;
		q.speed[1] = (q.speed[1] + py) * slow;
		q.speed[2] = (q.speed[2] + pz) * slow;
		q.at[0] += q.speed[0] * dt;
		q.at[1] += q.speed[1] * dt;
		q.at[2] += q.speed[2] * dt;
		q.angle += q.spin * dt;
		if (has_floor && q.at[1] < floor_y && q.speed[1] < 0.0f) {
			q.at[1] = floor_y;
			q.speed[1] *= nbounce;
			q.speed[0] *= 0.7f;
			q.speed[2] *= 0.7f;
			q.spin *= 0.6f;
		}
		float a = q.age;
		float k = a < 0.5f ? s0 + ds0 * a : sm + ds1 * (a - 0.5f);
		to[left].at[0] = q.at[0];
		to[left].at[1] = q.at[1];
		to[left].at[2] = q.at[2];
		to[left].size = k * q.size;
		to[left].angle = q.angle;
		to[left].tint = same_color ? flat_color : pack_rgba(cr + dr * a, cg + dg * a, cb + db * a, ca + da * a);
		g[left++] = q;
	}
	return left;
}

#ifdef __x86_64__
#ifdef __clang__
#pragma clang attribute push(__attribute__((target("avx2,fma"))), apply_to = function)
#else
#pragma GCC push_options
#pragma GCC target("avx2,fma")
#endif

static inline __m256 load2_f(const float *a, const float *b) {
	return _mm256_insertf128_ps(_mm256_castps128_ps256(_mm_loadu_ps(a)), _mm_loadu_ps(b), 1);
}
static inline void transpose4x8(__m256 *a, __m256 *b, __m256 *c, __m256 *d) {
	__m256 t0 = _mm256_unpacklo_ps(*a, *b), t1 = _mm256_unpackhi_ps(*a, *b);
	__m256 t2 = _mm256_unpacklo_ps(*c, *d), t3 = _mm256_unpackhi_ps(*c, *d);
	*a = _mm256_shuffle_ps(t0, t2, 0x44);
	*b = _mm256_shuffle_ps(t0, t2, 0xEE);
	*c = _mm256_shuffle_ps(t1, t3, 0x44);
	*d = _mm256_shuffle_ps(t1, t3, 0xEE);
}

static unsigned long grains_wide(Grain *restrict g, unsigned long n, const Rules *r, float dt, Spot *restrict to) {
	const float slow = 1.0f / (1.0f + r->drag * dt), px = r->pull[0] * dt, py = r->pull[1] * dt, pz = r->pull[2] * dt;
	const float s0 = r->size, ds0 = (r->size_middle - r->size) * 2.0f, sm = r->size_middle, ds1 = (r->size_end - r->size_middle) * 2.0f;
	const float cr = r->color[0], cg = r->color[1], cb = r->color[2], ca = r->color[3];
	const float dr = r->color_end[0] - cr, dg = r->color_end[1] - cg, db = r->color_end[2] - cb, da = r->color_end[3] - ca;
	const int same_color = dr == 0.0f && dg == 0.0f && db == 0.0f && da == 0.0f;
	const unsigned flat_color = same_color ? pack_rgba(cr, cg, cb, ca) : 0;
	const int has_floor = r->has_floor != 0;
	const float floor_y = r->floor, nbounce = -r->bounce;

	const __m256 vdt = _mm256_set1_ps(dt), vslow = _mm256_set1_ps(slow);
	const __m256 vpx = _mm256_set1_ps(px), vpy = _mm256_set1_ps(py), vpz = _mm256_set1_ps(pz);
	const __m256 vone = _mm256_set1_ps(1.0f), vhalf = _mm256_set1_ps(0.5f), vzero = _mm256_setzero_ps();
	const __m256 vfloor = _mm256_set1_ps(floor_y), vnb = _mm256_set1_ps(nbounce);
	const __m256 v07 = _mm256_set1_ps(0.7f), v06 = _mm256_set1_ps(0.6f);
	const __m256 vs0 = _mm256_set1_ps(s0), vds0 = _mm256_set1_ps(ds0), vsm = _mm256_set1_ps(sm), vds1 = _mm256_set1_ps(ds1);
	const __m256 vcr = _mm256_set1_ps(cr), vcg = _mm256_set1_ps(cg), vcb = _mm256_set1_ps(cb), vca = _mm256_set1_ps(ca);
	const __m256 vdr = _mm256_set1_ps(dr), vdg = _mm256_set1_ps(dg), vdb = _mm256_set1_ps(db), vda = _mm256_set1_ps(da);
	const __m256 v255 = _mm256_set1_ps(255.0f);
	unsigned long left = 0, i = 0;

	for (; i + 8 <= n; i += 8) {
		const float *p0 = &g[i].at[0];
		/* Each Grain is 11 floats: [at0, at1, at2, age], [sp0, sp1, sp2, pace], [angle, spin, size]. */
		__m256 x = load2_f(p0, p0 + 44), y = load2_f(p0 + 11, p0 + 55), z = load2_f(p0 + 22, p0 + 66), age = load2_f(p0 + 33, p0 + 77);
		__m256 vx = load2_f(p0 + 4, p0 + 48), vy = load2_f(p0 + 15, p0 + 59), vz = load2_f(p0 + 26, p0 + 70), pace = load2_f(p0 + 37, p0 + 81);
		transpose4x8(&x, &y, &z, &age);
		transpose4x8(&vx, &vy, &vz, &pace);
		age = _mm256_fmadd_ps(pace, vdt, age);
		int alive = _mm256_movemask_ps(_mm256_cmp_ps(age, vone, _CMP_LT_OQ));
		if (!alive) continue;
		__m256 ang = _mm256_setr_ps(g[i].angle, g[i + 1].angle, g[i + 2].angle, g[i + 3].angle, g[i + 4].angle, g[i + 5].angle, g[i + 6].angle, g[i + 7].angle);
		__m256 spn = _mm256_setr_ps(g[i].spin, g[i + 1].spin, g[i + 2].spin, g[i + 3].spin, g[i + 4].spin, g[i + 5].spin, g[i + 6].spin, g[i + 7].spin);
		__m256 gsz = _mm256_setr_ps(g[i].size, g[i + 1].size, g[i + 2].size, g[i + 3].size, g[i + 4].size, g[i + 5].size, g[i + 6].size, g[i + 7].size);
		vx = _mm256_mul_ps(_mm256_add_ps(vx, vpx), vslow);
		vy = _mm256_mul_ps(_mm256_add_ps(vy, vpy), vslow);
		vz = _mm256_mul_ps(_mm256_add_ps(vz, vpz), vslow);
		x = _mm256_fmadd_ps(vx, vdt, x);
		y = _mm256_fmadd_ps(vy, vdt, y);
		z = _mm256_fmadd_ps(vz, vdt, z);
		ang = _mm256_fmadd_ps(spn, vdt, ang);
		if (has_floor) {
			__m256 hit = _mm256_and_ps(_mm256_cmp_ps(y, vfloor, _CMP_LT_OQ), _mm256_cmp_ps(vy, vzero, _CMP_LT_OQ));
			if (_mm256_movemask_ps(hit)) {
				y = _mm256_blendv_ps(y, vfloor, hit);
				vy = _mm256_blendv_ps(vy, _mm256_mul_ps(vy, vnb), hit);
				vx = _mm256_blendv_ps(vx, _mm256_mul_ps(vx, v07), hit);
				vz = _mm256_blendv_ps(vz, _mm256_mul_ps(vz, v07), hit);
				spn = _mm256_blendv_ps(spn, _mm256_mul_ps(spn, v06), hit);
			}
		}
		__m256 k = _mm256_blendv_ps(_mm256_fmadd_ps(vds1, _mm256_sub_ps(age, vhalf), vsm), _mm256_fmadd_ps(vds0, age, vs0), _mm256_cmp_ps(age, vhalf, _CMP_LT_OQ));
		__m256 out_sz = _mm256_mul_ps(k, gsz);
		unsigned tints[8];
		if (same_color) {
			for (int j = 0; j < 8; j++) tints[j] = flat_color;
		} else {
			__m256 fr = _mm256_min_ps(_mm256_max_ps(_mm256_fmadd_ps(vdr, age, vcr), vzero), vone);
			__m256 fg = _mm256_min_ps(_mm256_max_ps(_mm256_fmadd_ps(vdg, age, vcg), vzero), vone);
			__m256 fb = _mm256_min_ps(_mm256_max_ps(_mm256_fmadd_ps(vdb, age, vcb), vzero), vone);
			__m256 fa = _mm256_min_ps(_mm256_max_ps(_mm256_fmadd_ps(vda, age, vca), vzero), vone);
			__m256i ir = _mm256_cvttps_epi32(_mm256_fmadd_ps(fr, v255, vhalf));
			__m256i ig = _mm256_cvttps_epi32(_mm256_fmadd_ps(fg, v255, vhalf));
			__m256i ib = _mm256_cvttps_epi32(_mm256_fmadd_ps(fb, v255, vhalf));
			__m256i ia = _mm256_cvttps_epi32(_mm256_fmadd_ps(fa, v255, vhalf));
			__m256i packed = _mm256_or_si256(_mm256_or_si256(ir, _mm256_slli_epi32(ig, 8)), _mm256_or_si256(_mm256_slli_epi32(ib, 16), _mm256_slli_epi32(ia, 24)));
			_mm256_storeu_si256((__m256i *)tints, packed);
		}
		if (alive == 255) {
			/* All 8 survived: transpose back in registers and store directly without stack arrays. */
			__m256 sx = x, sy = y, sz = z, ssz = out_sz;
			transpose4x8(&x, &y, &z, &age);
			transpose4x8(&vx, &vy, &vz, &pace);
			transpose4x8(&sx, &sy, &sz, &ssz);
			float aang[8], aspn[8], agsz[8];
			_mm256_storeu_ps(aang, ang); _mm256_storeu_ps(aspn, spn); _mm256_storeu_ps(agsz, gsz);
			__m128 g0[8] = {
				_mm256_castps256_ps128(x), _mm256_castps256_ps128(y), _mm256_castps256_ps128(z), _mm256_castps256_ps128(age),
				_mm256_extractf128_ps(x, 1), _mm256_extractf128_ps(y, 1), _mm256_extractf128_ps(z, 1), _mm256_extractf128_ps(age, 1)
			};
			__m128 g1[8] = {
				_mm256_castps256_ps128(vx), _mm256_castps256_ps128(vy), _mm256_castps256_ps128(vz), _mm256_castps256_ps128(pace),
				_mm256_extractf128_ps(vx, 1), _mm256_extractf128_ps(vy, 1), _mm256_extractf128_ps(vz, 1), _mm256_extractf128_ps(pace, 1)
			};
			__m128 s0_[8] = {
				_mm256_castps256_ps128(sx), _mm256_castps256_ps128(sy), _mm256_castps256_ps128(sz), _mm256_castps256_ps128(ssz),
				_mm256_extractf128_ps(sx, 1), _mm256_extractf128_ps(sy, 1), _mm256_extractf128_ps(sz, 1), _mm256_extractf128_ps(ssz, 1)
			};
			for (int j = 0; j < 8; j++, left++) {
				_mm_storeu_ps(to[left].at, s0_[j]);
				to[left].angle = aang[j];
				to[left].tint = tints[j];
				_mm_storeu_ps(g[left].at, g0[j]);
				_mm_storeu_ps(g[left].speed, g1[j]);
				g[left].angle = aang[j];
				g[left].spin = aspn[j];
				g[left].size = agsz[j];
			}
		} else {
			float ax[8], ay[8], az[8], aage[8], avx[8], avy[8], avz[8], apace[8], aang[8], aspn[8], agsz[8], aosz[8];
			_mm256_storeu_ps(ax, x); _mm256_storeu_ps(ay, y); _mm256_storeu_ps(az, z); _mm256_storeu_ps(aage, age);
			_mm256_storeu_ps(avx, vx); _mm256_storeu_ps(avy, vy); _mm256_storeu_ps(avz, vz); _mm256_storeu_ps(apace, pace);
			_mm256_storeu_ps(aang, ang); _mm256_storeu_ps(aspn, spn); _mm256_storeu_ps(agsz, gsz); _mm256_storeu_ps(aosz, out_sz);
			while (alive) {
				int j = __builtin_ctz((unsigned)alive);
				alive &= alive - 1;
				to[left] = (Spot){ { ax[j], ay[j], az[j] }, aosz[j], aang[j], tints[j] };
				g[left] = (Grain){ { ax[j], ay[j], az[j] }, aage[j], { avx[j], avy[j], avz[j] }, apace[j], aang[j], aspn[j], agsz[j] };
				left++;
			}
		}
	}
	/* Scalar tail for the last 0..7 grains, compacting directly into `g[left]`. */
	for (; i < n; i++) {
		Grain q = g[i];
		q.age += q.pace * dt;
		if (q.age >= 1.0f) continue;
		q.speed[0] = (q.speed[0] + px) * slow;
		q.speed[1] = (q.speed[1] + py) * slow;
		q.speed[2] = (q.speed[2] + pz) * slow;
		q.at[0] += q.speed[0] * dt;
		q.at[1] += q.speed[1] * dt;
		q.at[2] += q.speed[2] * dt;
		q.angle += q.spin * dt;
		if (has_floor && q.at[1] < floor_y && q.speed[1] < 0.0f) {
			q.at[1] = floor_y;
			q.speed[1] *= nbounce;
			q.speed[0] *= 0.7f;
			q.speed[2] *= 0.7f;
			q.spin *= 0.6f;
		}
		float a = q.age;
		float k = a < 0.5f ? s0 + ds0 * a : sm + ds1 * (a - 0.5f);
		to[left] = (Spot){ { q.at[0], q.at[1], q.at[2] }, k * q.size, q.angle, same_color ? flat_color : pack_rgba(cr + dr * a, cg + dg * a, cb + db * a, ca + da * a) };
		g[left++] = q;
	}
	return left;
}
#ifdef __clang__
#pragma clang attribute pop
#else
#pragma GCC pop_options
#endif

static int grains_use_wide(void) {
	static int is = -1;
	if (is < 0) is = __builtin_cpu_supports("avx2") && __builtin_cpu_supports("fma");
	return is;
}
#endif

/* Moves all of them, takes out those that are over, and returns how many are left. */
uint64_t b2d_grains(Grain *g, size_t n, const Rules *r, float dt, Spot *to) {
#ifdef __x86_64__
	if (grains_use_wide()) return grains_wide(g, n, r, dt, to);
#endif
	return grains_any(g, n, r, dt, to);
}
