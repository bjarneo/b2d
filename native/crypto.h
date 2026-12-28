/* Shared constant-time X25519 + ChaCha20-Poly1305 AEAD (RFC 7748 / RFC 8439) for native & WebAssembly.
   Include after defining `static void rand_bytes(unsigned char *to, size_t n)`. */
#ifndef B2D_CRYPTO_H
#define B2D_CRYPTO_H
#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* --- Constant-time X25519 (RFC 7748, TweetNaCl 16-limb GF(2^255-19)) --- */
typedef int64_t b2d_fe[16];
static void fe_carry(b2d_fe o) {
	for (int i = 0; i < 16; i++) {
		o[i] += (1LL << 16);
		int64_t c = o[i] >> 16;
		o[(i + 1) * (i < 15)] += c - 1 + 37 * (c - 1) * (i == 15);
		o[i] -= c << 16;
	}
}
static void fe_swap(b2d_fe p, b2d_fe q, int b) {
	int64_t c = ~(int64_t)(b - 1);
	for (int i = 0; i < 16; i++) { int64_t t = c & (p[i] ^ q[i]); p[i] ^= t; q[i] ^= t; }
}
static void fe_from(b2d_fe o, const unsigned char *n) {
	for (int i = 0; i < 16; i++) o[i] = (int64_t)n[2 * i] + ((int64_t)n[2 * i + 1] << 8);
	o[15] &= 0x7fff;
}
static void fe_to(unsigned char *o, const b2d_fe n) {
	b2d_fe t, m;
	for (int i = 0; i < 16; i++) t[i] = n[i];
	fe_carry(t); fe_carry(t); fe_carry(t);
	for (int j = 0; j < 2; j++) {
		m[0] = t[0] - 0xffed;
		for (int i = 1; i < 15; i++) { m[i] = t[i] - 0xffff - ((m[i - 1] >> 16) & 1); m[i - 1] &= 0xffff; }
		m[15] = t[15] - 0x7fff - ((m[14] >> 16) & 1);
		int b = (int)((m[15] >> 16) & 1);
		m[14] &= 0xffff;
		fe_swap(t, m, 1 - b);
	}
	for (int i = 0; i < 16; i++) { o[2 * i] = (unsigned char)(t[i] & 0xff); o[2 * i + 1] = (unsigned char)(t[i] >> 8); }
}
static void fe_add(b2d_fe o, const b2d_fe a, const b2d_fe b) { for (int i = 0; i < 16; i++) o[i] = a[i] + b[i]; }
static void fe_sub(b2d_fe o, const b2d_fe a, const b2d_fe b) { for (int i = 0; i < 16; i++) o[i] = a[i] - b[i]; }
static void fe_mul(b2d_fe o, const b2d_fe a, const b2d_fe b) {
	int64_t t[31] = { 0 };
	for (int i = 0; i < 16; i++) for (int j = 0; j < 16; j++) t[i + j] += a[i] * b[j];
	for (int i = 0; i < 15; i++) t[i] += 38 * t[i + 16];
	for (int i = 0; i < 16; i++) o[i] = t[i];
	fe_carry(o); fe_carry(o);
}
static void fe_sq(b2d_fe o, const b2d_fe a) { fe_mul(o, a, a); }
static void fe_inv(b2d_fe o, const b2d_fe i) {
	b2d_fe c;
	for (int a = 0; a < 16; a++) c[a] = i[a];
	for (int a = 253; a >= 0; a--) { fe_sq(c, c); if (a != 2 && a != 4) fe_mul(c, c, i); }
	for (int a = 0; a < 16; a++) o[a] = c[a];
}
static void x25519_scalarmult(unsigned char q[32], const unsigned char n[32], const unsigned char p[32]) {
	static const b2d_fe _121665 = { 0xdb41, 1 };
	unsigned char z[32];
	b2d_fe x, a = { 1 }, b, c = { 0 }, d = { 1 }, e, f;
	memcpy(z, n, 32);
	z[31] = (unsigned char)((z[31] & 127) | 64);
	z[0] &= 248;
	fe_from(x, p);
	for (int i = 0; i < 16; i++) b[i] = x[i];
	for (int i = 254; i >= 0; i--) {
		int r = (z[i >> 3] >> (i & 7)) & 1;
		fe_swap(a, b, r); fe_swap(c, d, r);
		fe_add(e, a, c); fe_sub(a, a, c); fe_add(c, b, d); fe_sub(b, b, d);
		fe_sq(d, e); fe_sq(f, a); fe_mul(a, c, a); fe_mul(c, b, e);
		fe_add(e, a, c); fe_sub(a, a, c); fe_sq(b, a); fe_sub(c, d, f);
		fe_mul(a, c, _121665); fe_add(a, a, d); fe_mul(c, c, a); fe_mul(a, d, f);
		fe_mul(d, b, x); fe_sq(b, e);
		fe_swap(a, b, r); fe_swap(c, d, r);
	}
	fe_inv(c, c);
	fe_mul(a, a, c);
	fe_to(q, a);
}

/* --- ChaCha20 + Poly1305 AEAD (RFC 8439) --- */
static inline uint32_t load32_le(const unsigned char *p) { uint32_t v; memcpy(&v, p, 4); return v; }
static inline uint64_t load64_le(const unsigned char *p) { uint64_t v; memcpy(&v, p, 8); return v; }
static inline void store32_le(unsigned char *p, uint32_t v) { memcpy(p, &v, 4); }
static inline void store64_le(unsigned char *p, uint64_t v) { memcpy(p, &v, 8); }
#define B2D_ROTL32(v, n) (((v) << (n)) | ((v) >> (32 - (n))))
#define B2D_QR(a, b, c, d) do { a += b; d ^= a; d = B2D_ROTL32(d, 16); c += d; b ^= c; b = B2D_ROTL32(b, 12); a += b; d ^= a; d = B2D_ROTL32(d, 8); c += d; b ^= c; b = B2D_ROTL32(b, 7); } while (0)

#if defined(__x86_64__) && !defined(__wasm__)
static inline __m128i rotl32_sse2(__m128i v, int n) {
	return _mm_or_si128(_mm_slli_epi32(v, n), _mm_srli_epi32(v, 32 - n));
}
#define SSE2_HALF(r0, r1, r2, r3) do { \
	r0 = _mm_add_epi32(r0, r1); r3 = _mm_xor_si128(r3, r0); r3 = rotl32_sse2(r3, 16); \
	r2 = _mm_add_epi32(r2, r3); r1 = _mm_xor_si128(r1, r2); r1 = rotl32_sse2(r1, 12); \
	r0 = _mm_add_epi32(r0, r1); r3 = _mm_xor_si128(r3, r0); r3 = rotl32_sse2(r3, 8); \
	r2 = _mm_add_epi32(r2, r3); r1 = _mm_xor_si128(r1, r2); r1 = rotl32_sse2(r1, 7); \
} while (0)

static void chacha20_block(const unsigned char key[32], uint32_t counter, const unsigned char nonce[12], unsigned char out[64]) {
	__m128i s0 = _mm_setr_epi32(0x61707865, 0x3320646e, 0x79622d32, 0x6b206574);
	__m128i s1 = _mm_loadu_si128((const __m128i *)(key));
	__m128i s2 = _mm_loadu_si128((const __m128i *)(key + 16));
	__m128i s3 = _mm_setr_epi32((int)counter, (int)load32_le(nonce), (int)load32_le(nonce + 4), (int)load32_le(nonce + 8));
	__m128i r0 = s0, r1 = s1, r2 = s2, r3 = s3;
	for (int i = 0; i < 10; i++) {
		SSE2_HALF(r0, r1, r2, r3);
		r1 = _mm_shuffle_epi32(r1, 0x39); r2 = _mm_shuffle_epi32(r2, 0x4E); r3 = _mm_shuffle_epi32(r3, 0x93);
		SSE2_HALF(r0, r1, r2, r3);
		r1 = _mm_shuffle_epi32(r1, 0x93); r2 = _mm_shuffle_epi32(r2, 0x4E); r3 = _mm_shuffle_epi32(r3, 0x39);
	}
	_mm_storeu_si128((__m128i *)(out + 0), _mm_add_epi32(r0, s0));
	_mm_storeu_si128((__m128i *)(out + 16), _mm_add_epi32(r1, s1));
	_mm_storeu_si128((__m128i *)(out + 32), _mm_add_epi32(r2, s2));
	_mm_storeu_si128((__m128i *)(out + 48), _mm_add_epi32(r3, s3));
}

__attribute__((target("avx2")))
static void chacha20_xor_avx2(const unsigned char key[32], uint32_t counter, const unsigned char nonce[12], const unsigned char *in, unsigned char *out, size_t n) {
	const __m256i shuf16 = _mm256_setr_epi8(2,3,0,1, 6,7,4,5, 10,11,8,9, 14,15,12,13, 2,3,0,1, 6,7,4,5, 10,11,8,9, 14,15,12,13);
	const __m256i shuf8  = _mm256_setr_epi8(3,0,1,2, 7,4,5,6, 11,8,9,10, 15,12,13,14, 3,0,1,2, 7,4,5,6, 11,8,9,10, 15,12,13,14);
	const __m256i c0 = _mm256_set1_epi32(0x61707865), c1 = _mm256_set1_epi32(0x3320646e);
	const __m256i c2 = _mm256_set1_epi32(0x79622d32), c3 = _mm256_set1_epi32(0x6b206574);
	const __m256i k0 = _mm256_set1_epi32((int)load32_le(key + 0)),  k1 = _mm256_set1_epi32((int)load32_le(key + 4));
	const __m256i k2 = _mm256_set1_epi32((int)load32_le(key + 8)),  k3 = _mm256_set1_epi32((int)load32_le(key + 12));
	const __m256i k4 = _mm256_set1_epi32((int)load32_le(key + 16)), k5 = _mm256_set1_epi32((int)load32_le(key + 20));
	const __m256i k6 = _mm256_set1_epi32((int)load32_le(key + 24)), k7 = _mm256_set1_epi32((int)load32_le(key + 28));
	const __m256i n0 = _mm256_set1_epi32((int)load32_le(nonce + 0)), n1 = _mm256_set1_epi32((int)load32_le(nonce + 4)), n2 = _mm256_set1_epi32((int)load32_le(nonce + 8));
	const __m256i ramp = _mm256_setr_epi32(0, 1, 2, 3, 4, 5, 6, 7);
#define QR8(a, b, c, d) do { \
	a = _mm256_add_epi32(a, b); d = _mm256_shuffle_epi8(_mm256_xor_si256(d, a), shuf16); \
	c = _mm256_add_epi32(c, d); b = _mm256_xor_si256(b, c); b = _mm256_or_si256(_mm256_slli_epi32(b, 12), _mm256_srli_epi32(b, 20)); \
	a = _mm256_add_epi32(a, b); d = _mm256_shuffle_epi8(_mm256_xor_si256(d, a), shuf8); \
	c = _mm256_add_epi32(c, d); b = _mm256_xor_si256(b, c); b = _mm256_or_si256(_mm256_slli_epi32(b, 7), _mm256_srli_epi32(b, 25)); \
} while (0)
#define TR4(v0, v1, v2, v3, u0, u1, u2, u3) do { \
	__m256i t0 = _mm256_unpacklo_epi32(v0, v1), t1 = _mm256_unpackhi_epi32(v0, v1); \
	__m256i t2 = _mm256_unpacklo_epi32(v2, v3), t3 = _mm256_unpackhi_epi32(v2, v3); \
	u0 = _mm256_unpacklo_epi64(t0, t2); u1 = _mm256_unpackhi_epi64(t0, t2); \
	u2 = _mm256_unpacklo_epi64(t1, t3); u3 = _mm256_unpackhi_epi64(t1, t3); \
} while (0)
#define XOR_PAIR(a, b, off0, off4) do { \
	__m256i lo = _mm256_permute2x128_si256(a, b, 0x20), hi = _mm256_permute2x128_si256(a, b, 0x31); \
	_mm256_storeu_si256((__m256i *)(out + i + (off0)), _mm256_xor_si256(_mm256_loadu_si256((const __m256i *)(in + i + (off0))), lo)); \
	_mm256_storeu_si256((__m256i *)(out + i + (off4)), _mm256_xor_si256(_mm256_loadu_si256((const __m256i *)(in + i + (off4))), hi)); \
} while (0)
#define CHACHA8_CORE(ctr_val) \
	__m256i ctr = _mm256_add_epi32(_mm256_set1_epi32((int)(ctr_val)), ramp); \
	__m256i x0 = c0, x1 = c1, x2 = c2, x3 = c3, x4 = k0, x5 = k1, x6 = k2, x7 = k3; \
	__m256i x8 = k4, x9 = k5, x10 = k6, x11 = k7, x12 = ctr, x13 = n0, x14 = n1, x15 = n2; \
	for (int r = 0; r < 10; r++) { \
		QR8(x0, x4, x8, x12);  QR8(x1, x5, x9, x13);  QR8(x2, x6, x10, x14); QR8(x3, x7, x11, x15); \
		QR8(x0, x5, x10, x15); QR8(x1, x6, x11, x12); QR8(x2, x7, x8, x13);  QR8(x3, x4, x9, x14); \
	} \
	x0 = _mm256_add_epi32(x0, c0);   x1 = _mm256_add_epi32(x1, c1);   x2 = _mm256_add_epi32(x2, c2);   x3 = _mm256_add_epi32(x3, c3); \
	x4 = _mm256_add_epi32(x4, k0);   x5 = _mm256_add_epi32(x5, k1);   x6 = _mm256_add_epi32(x6, k2);   x7 = _mm256_add_epi32(x7, k3); \
	x8 = _mm256_add_epi32(x8, k4);   x9 = _mm256_add_epi32(x9, k5);   x10 = _mm256_add_epi32(x10, k6); x11 = _mm256_add_epi32(x11, k7); \
	x12 = _mm256_add_epi32(x12, ctr); x13 = _mm256_add_epi32(x13, n0); x14 = _mm256_add_epi32(x14, n1); x15 = _mm256_add_epi32(x15, n2);
	size_t i = 0;
	for (; i + 512 <= n; i += 512, counter += 8) {
		CHACHA8_CORE(counter)
		__m256i a0, a1, a2, a3, b0, b1, b2, b3;
		TR4(x0, x1, x2, x3, a0, a1, a2, a3);
		TR4(x4, x5, x6, x7, b0, b1, b2, b3);
		XOR_PAIR(a0, b0, 0, 256); XOR_PAIR(a1, b1, 64, 320); XOR_PAIR(a2, b2, 128, 384); XOR_PAIR(a3, b3, 192, 448);
		TR4(x8, x9, x10, x11, a0, a1, a2, a3);
		TR4(x12, x13, x14, x15, b0, b1, b2, b3);
		XOR_PAIR(a0, b0, 32, 288); XOR_PAIR(a1, b1, 96, 352); XOR_PAIR(a2, b2, 160, 416); XOR_PAIR(a3, b3, 224, 480);
	}
	if (n - i >= 192) {
		unsigned char ks[512] __attribute__((aligned(32)));
		CHACHA8_CORE(counter)
		__m256i a0, a1, a2, a3, b0, b1, b2, b3;
#define ST_PAIR(a, b, off0, off4) do { \
	_mm256_store_si256((__m256i *)(ks + (off0)), _mm256_permute2x128_si256(a, b, 0x20)); \
	_mm256_store_si256((__m256i *)(ks + (off4)), _mm256_permute2x128_si256(a, b, 0x31)); \
} while (0)
		TR4(x0, x1, x2, x3, a0, a1, a2, a3);
		TR4(x4, x5, x6, x7, b0, b1, b2, b3);
		ST_PAIR(a0, b0, 0, 256); ST_PAIR(a1, b1, 64, 320); ST_PAIR(a2, b2, 128, 384); ST_PAIR(a3, b3, 192, 448);
		TR4(x8, x9, x10, x11, a0, a1, a2, a3);
		TR4(x12, x13, x14, x15, b0, b1, b2, b3);
		ST_PAIR(a0, b0, 32, 288); ST_PAIR(a1, b1, 96, 352); ST_PAIR(a2, b2, 160, 416); ST_PAIR(a3, b3, 224, 480);
#undef ST_PAIR
		size_t rem = n - i, k = 0;
		for (; k + 32 <= rem; k += 32)
			_mm256_storeu_si256((__m256i *)(out + i + k), _mm256_xor_si256(_mm256_loadu_si256((const __m256i *)(in + i + k)), _mm256_load_si256((const __m256i *)(ks + k))));
		for (; k < rem; k++) out[i + k] = in[i + k] ^ ks[k];
		return;
	}
#undef CHACHA8_CORE
#undef QR8
#undef TR4
#undef XOR_PAIR
	unsigned char blk[64];
	while (i < n) {
		chacha20_block(key, counter++, nonce, blk);
		size_t chunk = n - i < 64 ? n - i : 64;
		if (chunk == 64) {
			for (int k = 0; k < 64; k += 16)
				_mm_storeu_si128((__m128i *)(out + i + k), _mm_xor_si128(_mm_loadu_si128((const __m128i *)(in + i + k)), _mm_loadu_si128((const __m128i *)(blk + k))));
		} else {
			for (size_t k = 0; k < chunk; k++) out[i + k] = in[i + k] ^ blk[k];
		}
		i += chunk;
	}
}

static void chacha20_xor(const unsigned char key[32], uint32_t counter, const unsigned char nonce[12], const unsigned char *in, unsigned char *out, size_t n) {
	static int has_avx2 = -1;
	if (has_avx2 < 0) has_avx2 = __builtin_cpu_supports("avx2") != 0;
	if (has_avx2 && n >= 192) { chacha20_xor_avx2(key, counter, nonce, in, out, n); return; }
	unsigned char blk[64];
	size_t i = 0;
	while (i + 64 <= n) {
		chacha20_block(key, counter++, nonce, blk);
		for (int k = 0; k < 64; k += 16)
			_mm_storeu_si128((__m128i *)(out + i + k), _mm_xor_si128(_mm_loadu_si128((const __m128i *)(in + i + k)), _mm_loadu_si128((const __m128i *)(blk + k))));
		i += 64;
	}
	if (i < n) {
		chacha20_block(key, counter, nonce, blk);
		for (size_t k = 0; i + k < n; k++) out[i + k] = in[i + k] ^ blk[k];
	}
}
#else
static void chacha20_block(const unsigned char key[32], uint32_t counter, const unsigned char nonce[12], unsigned char out[64]) {
	uint32_t s[16], x[16];
	s[0] = 0x61707865u; s[1] = 0x3320646eu; s[2] = 0x79622d32u; s[3] = 0x6b206574u;
	for (int i = 0; i < 8; i++) s[4 + i] = load32_le(key + i * 4);
	s[12] = counter;
	for (int i = 0; i < 3; i++) s[13 + i] = load32_le(nonce + i * 4);
	memcpy(x, s, sizeof x);
	for (int i = 0; i < 10; i++) {
		B2D_QR(x[0], x[4], x[8], x[12]); B2D_QR(x[1], x[5], x[9], x[13]); B2D_QR(x[2], x[6], x[10], x[14]); B2D_QR(x[3], x[7], x[11], x[15]);
		B2D_QR(x[0], x[5], x[10], x[15]); B2D_QR(x[1], x[6], x[11], x[12]); B2D_QR(x[2], x[7], x[8], x[13]); B2D_QR(x[3], x[4], x[9], x[14]);
	}
	for (int i = 0; i < 16; i++) store32_le(out + i * 4, x[i] + s[i]);
}
static void chacha20_xor(const unsigned char key[32], uint32_t counter, const unsigned char nonce[12], const unsigned char *in, unsigned char *out, size_t n) {
	unsigned char blk[64];
	size_t i = 0;
	while (i < n) {
		chacha20_block(key, counter++, nonce, blk);
		size_t chunk = n - i < 64 ? n - i : 64;
		for (size_t k = 0; k < chunk; k++) out[i + k] = in[i + k] ^ blk[k];
		i += chunk;
	}
}
#endif

#ifdef __SIZEOF_INT128__
typedef struct { uint64_t r0, r1, s1, h0, h1, h2, pad0, pad1; unsigned char buf[16]; size_t left; } B2dPoly;
static void poly_init(B2dPoly *st, const unsigned char key[32]) {
	memset(st, 0, sizeof *st);
	st->r0 = load64_le(key + 0) & 0x0ffffffc0fffffffULL;
	st->r1 = load64_le(key + 8) & 0x0ffffffc0ffffffcULL;
	st->s1 = st->r1 + (st->r1 >> 2);
	st->pad0 = load64_le(key + 16);
	st->pad1 = load64_le(key + 24);
}
static inline void poly_block(B2dPoly *st, const unsigned char m[16], uint64_t hibit) {
	uint64_t r0 = st->r0, r1 = st->r1, s1 = st->s1;
	__uint128_t t0 = (__uint128_t)st->h0 + load64_le(m + 0);
	uint64_t h0 = (uint64_t)t0;
	__uint128_t t1 = (__uint128_t)st->h1 + load64_le(m + 8) + (uint64_t)(t0 >> 64);
	uint64_t h1 = (uint64_t)t1;
	uint64_t h2 = st->h2 + hibit + (uint64_t)(t1 >> 64);
	__uint128_t d0 = (__uint128_t)h0 * r0 + (__uint128_t)h1 * s1;
	__uint128_t d1 = (__uint128_t)h0 * r1 + (__uint128_t)h1 * r0 + (__uint128_t)h2 * s1 + (uint64_t)(d0 >> 64);
	uint64_t c = (uint64_t)(d1 >> 64) + h2 * r0;
	__uint128_t f0 = (__uint128_t)(uint64_t)d0 + (c & ~3ULL) + (c >> 2);
	__uint128_t f1 = (__uint128_t)(uint64_t)d1 + (uint64_t)(f0 >> 64);
	st->h0 = (uint64_t)f0;
	st->h1 = (uint64_t)f1;
	st->h2 = (c & 3ULL) + (uint64_t)(f1 >> 64);
}
static void poly_update(B2dPoly *st, const unsigned char *m, size_t n) {
	while (n > 0) {
		if (st->left == 0 && n >= 16) { poly_block(st, m, 1ULL); m += 16; n -= 16; continue; }
		size_t take = 16 - st->left;
		if (take > n) take = n;
		memcpy(st->buf + st->left, m, take);
		st->left += take; m += take; n -= take;
		if (st->left == 16) { poly_block(st, st->buf, 1ULL); st->left = 0; }
	}
}
static void poly_pad16(B2dPoly *st) {
	if (st->left) {
		memset(st->buf + st->left, 0, 16 - st->left);
		poly_block(st, st->buf, 1ULL);
		st->left = 0;
	}
}
static void poly_finish(B2dPoly *st, unsigned char mac[16]) {
	if (st->left) {
		st->buf[st->left++] = 1;
		while (st->left < 16) st->buf[st->left++] = 0;
		poly_block(st, st->buf, 0ULL);
	}
	uint64_t h0 = st->h0, h1 = st->h1, h2 = st->h2;
	__uint128_t g0 = (__uint128_t)h0 + 5ULL;
	__uint128_t g1 = (__uint128_t)h1 + (uint64_t)(g0 >> 64);
	uint64_t g2 = h2 + (uint64_t)(g1 >> 64);
	uint64_t mask = (uint64_t)(-(int64_t)(g2 >> 2));
	h0 = (h0 & ~mask) | ((uint64_t)g0 & mask);
	h1 = (h1 & ~mask) | ((uint64_t)g1 & mask);
	__uint128_t f0 = (__uint128_t)h0 + st->pad0;
	uint64_t f1 = h1 + st->pad1 + (uint64_t)(f0 >> 64);
	store64_le(mac + 0, (uint64_t)f0);
	store64_le(mac + 8, f1);
}
#else
typedef struct { uint32_t r[5], h[5], pad[4]; unsigned char buf[16]; size_t left; } B2dPoly;
static void poly_init(B2dPoly *st, const unsigned char key[32]) {
	memset(st, 0, sizeof *st);
	st->r[0] = (load32_le(key + 0)) & 0x3ffffffu;
	st->r[1] = (load32_le(key + 3) >> 2) & 0x3ffff03u;
	st->r[2] = (load32_le(key + 6) >> 4) & 0x3ffc0ffu;
	st->r[3] = (load32_le(key + 9) >> 6) & 0x3f03fffu;
	st->r[4] = (load32_le(key + 12) >> 8) & 0x00fffffu;
	for (int i = 0; i < 4; i++) st->pad[i] = load32_le(key + 16 + i * 4);
}
static void poly_block(B2dPoly *st, const unsigned char m[16], uint32_t hibit) {
	uint32_t r0 = st->r[0], r1 = st->r[1], r2 = st->r[2], r3 = st->r[3], r4 = st->r[4];
	uint32_t s1 = r1 * 5, s2 = r2 * 5, s3 = r3 * 5, s4 = r4 * 5;
	uint32_t h0 = st->h[0] + (load32_le(m + 0) & 0x3ffffffu);
	uint32_t h1 = st->h[1] + ((load32_le(m + 3) >> 2) & 0x3ffffffu);
	uint32_t h2 = st->h[2] + ((load32_le(m + 6) >> 4) & 0x3ffffffu);
	uint32_t h3 = st->h[3] + ((load32_le(m + 9) >> 6) & 0x3ffffffu);
	uint32_t h4 = st->h[4] + ((load32_le(m + 12) >> 8) | hibit);
	uint64_t d0 = (uint64_t)h0 * r0 + (uint64_t)h1 * s4 + (uint64_t)h2 * s3 + (uint64_t)h3 * s2 + (uint64_t)h4 * s1;
	uint64_t d1 = (uint64_t)h0 * r1 + (uint64_t)h1 * r0 + (uint64_t)h2 * s4 + (uint64_t)h3 * s3 + (uint64_t)h4 * s2;
	uint64_t d2 = (uint64_t)h0 * r2 + (uint64_t)h1 * r1 + (uint64_t)h2 * r0 + (uint64_t)h3 * s4 + (uint64_t)h4 * s3;
	uint64_t d3 = (uint64_t)h0 * r3 + (uint64_t)h1 * r2 + (uint64_t)h2 * r1 + (uint64_t)h3 * r0 + (uint64_t)h4 * s4;
	uint64_t d4 = (uint64_t)h0 * r4 + (uint64_t)h1 * r3 + (uint64_t)h2 * r2 + (uint64_t)h3 * r1 + (uint64_t)h4 * r0;
	uint32_t c;
	c = (uint32_t)(d0 >> 26); h0 = (uint32_t)d0 & 0x3ffffffu; d1 += c;
	c = (uint32_t)(d1 >> 26); h1 = (uint32_t)d1 & 0x3ffffffu; d2 += c;
	c = (uint32_t)(d2 >> 26); h2 = (uint32_t)d2 & 0x3ffffffu; d3 += c;
	c = (uint32_t)(d3 >> 26); h3 = (uint32_t)d3 & 0x3ffffffu; d4 += c;
	c = (uint32_t)(d4 >> 26); h4 = (uint32_t)d4 & 0x3ffffffu; h0 += c * 5;
	c = h0 >> 26; h0 &= 0x3ffffffu; h1 += c;
	st->h[0] = h0; st->h[1] = h1; st->h[2] = h2; st->h[3] = h3; st->h[4] = h4;
}
static void poly_update(B2dPoly *st, const unsigned char *m, size_t n) {
	while (n > 0) {
		if (st->left == 0 && n >= 16) { poly_block(st, m, 1u << 24); m += 16; n -= 16; continue; }
		size_t take = 16 - st->left;
		if (take > n) take = n;
		memcpy(st->buf + st->left, m, take);
		st->left += take; m += take; n -= take;
		if (st->left == 16) { poly_block(st, st->buf, 1u << 24); st->left = 0; }
	}
}
static void poly_pad16(B2dPoly *st) {
	if (st->left) {
		unsigned char zero[16] = { 0 };
		poly_update(st, zero, 16 - st->left);
	}
}
static void poly_finish(B2dPoly *st, unsigned char mac[16]) {
	if (st->left) {
		st->buf[st->left++] = 1;
		while (st->left < 16) st->buf[st->left++] = 0;
		poly_block(st, st->buf, 0);
	}
	uint32_t h0 = st->h[0], h1 = st->h[1], h2 = st->h[2], h3 = st->h[3], h4 = st->h[4], c;
	c = h1 >> 26; h1 &= 0x3ffffffu; h2 += c;
	c = h2 >> 26; h2 &= 0x3ffffffu; h3 += c;
	c = h3 >> 26; h3 &= 0x3ffffffu; h4 += c;
	c = h4 >> 26; h4 &= 0x3ffffffu; h0 += c * 5;
	c = h0 >> 26; h0 &= 0x3ffffffu; h1 += c;
	uint32_t g0 = h0 + 5; c = g0 >> 26; g0 &= 0x3ffffffu;
	uint32_t g1 = h1 + c; c = g1 >> 26; g1 &= 0x3ffffffu;
	uint32_t g2 = h2 + c; c = g2 >> 26; g2 &= 0x3ffffffu;
	uint32_t g3 = h3 + c; c = g3 >> 26; g3 &= 0x3ffffffu;
	uint32_t g4 = h4 + c - (1u << 26);
	uint32_t mask = (g4 >> 31) - 1u;
	h0 = (h0 & ~mask) | (g0 & mask); h1 = (h1 & ~mask) | (g1 & mask);
	h2 = (h2 & ~mask) | (g2 & mask); h3 = (h3 & ~mask) | (g3 & mask); h4 = (h4 & ~mask) | (g4 & mask);
	uint64_t f;
	f = (uint64_t)((h0) | (h1 << 26)) + st->pad[0]; h0 = (uint32_t)f;
	f = (uint64_t)((h1 >> 6) | (h2 << 20)) + st->pad[1] + (f >> 32); h1 = (uint32_t)f;
	f = (uint64_t)((h2 >> 12) | (h3 << 14)) + st->pad[2] + (f >> 32); h2 = (uint32_t)f;
	f = (uint64_t)((h3 >> 18) | (h4 << 8)) + st->pad[3] + (f >> 32); h3 = (uint32_t)f;
	store32_le(mac + 0, h0); store32_le(mac + 4, h1); store32_le(mac + 8, h2); store32_le(mac + 12, h3);
}
#endif

static void aead_tag(const unsigned char otk[32], const unsigned char *aad, size_t aad_len, const unsigned char *ct, size_t ct_len, unsigned char tag[16]) {
	B2dPoly st;
	unsigned char lens[16];
	poly_init(&st, otk);
	if (aad_len) { poly_update(&st, aad, aad_len); poly_pad16(&st); }
	if (ct_len) { poly_update(&st, ct, ct_len); poly_pad16(&st); }
	store64_le(lens, (uint64_t)aad_len);
	store64_le(lens + 8, (uint64_t)ct_len);
	poly_update(&st, lens, 16);
	poly_finish(&st, tag);
}

void b2d_net_keypair(unsigned char *priv, size_t pn, unsigned char *pub, size_t bn) {
	static const unsigned char BASE[32] = { 9 };
	if (pn < 32 || bn < 32) return;
	rand_bytes(priv, 32);
	priv[0] &= 248;
	priv[31] = (unsigned char)((priv[31] & 127) | 64);
	x25519_scalarmult(pub, priv, BASE);
}
void b2d_net_shared(const unsigned char *priv, size_t pn, const unsigned char *peer_pub, size_t bn, uint64_t nonce, unsigned char *out_key, size_t on) {
	unsigned char ss[32], n12[12] = { 'b', '2', 'd', 'K' }, blk[64];
	if (pn < 32 || bn < 32 || on < 32) return;
	x25519_scalarmult(ss, priv, peer_pub);
	store64_le(n12 + 4, nonce);
	chacha20_block(ss, 0, n12, blk);
	memcpy(out_key, blk, 32);
}
void b2d_net_encrypt(const unsigned char *key, size_t kn, uint64_t side, uint64_t pkt_id, const unsigned char *aad, size_t aad_len, const unsigned char *plain, size_t plen, unsigned char *out, size_t on) {
	unsigned char nonce[12], otk[64];
	if (kn < 32 || on < plen + 16) return;
	store32_le(nonce, (uint32_t)side);
	store64_le(nonce + 4, pkt_id);
	chacha20_block(key, 0, nonce, otk);
	chacha20_xor(key, 1, nonce, plain, out, plen);
	aead_tag(otk, aad, aad_len, out, plen, out + plen);
}
int b2d_net_decrypt(const unsigned char *key, size_t kn, uint64_t side, uint64_t pkt_id, const unsigned char *aad, size_t aad_len, const unsigned char *ct, size_t total_len, unsigned char *plain, size_t pn) {
	unsigned char nonce[12], otk[64], want[16], diff = 0;
	if (kn < 32 || total_len < 16 || pn < total_len - 16) return 0;
	size_t clen = total_len - 16;
	store32_le(nonce, (uint32_t)side);
	store64_le(nonce + 4, pkt_id);
	chacha20_block(key, 0, nonce, otk);
	aead_tag(otk, aad, aad_len, ct, clen, want);
	for (int i = 0; i < 16; i++) diff |= want[i] ^ ct[clen + (size_t)i];
	if (diff != 0) return 0;
	chacha20_xor(key, 1, nonce, ct, plain, clen);
	return 1;
}
#endif
