/* The network: one dual-stack UDP socket for each `Net`, plus X25519 key exchange and ChaCha20-Poly1305 AEAD. */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <SDL3/SDL.h>
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netdb.h>
#include <netinet/in.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/random.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>
#ifdef __x86_64__
#include <immintrin.h>
#endif

enum { SLOT = 1280, BATCH = 64, QUEUE = 16384, MAX_V6 = 255 };

/* One packet on its way: the other side, its place in the bytes, and when it came.
   IPv4 addresses are stored directly in host byte order; native IPv6 addresses use handles 0xFF000001..0xFF0000FF. */
typedef struct { unsigned ip, port, at, len; double when; } Slip;
typedef struct { unsigned ip, mask, all, here; } Card;
typedef struct { float loss, twice, harm, delay, jitter, rate; unsigned here; } Bad;

typedef struct { double due; unsigned ip, port, len; unsigned char *data; } Late;
typedef struct {
	int fd, v6;
	unsigned port;
	Bad bad;
	int is_bad;
	uint64_t dice;
	double free_at;
	Late *late;
	unsigned n_late;
	struct in6_addr v6_peers[MAX_V6];
	unsigned n_v6;
} Net;

static double clock_of(clockid_t c) {
	struct timespec t;
	clock_gettime(c, &t);
	return (double)t.tv_sec + (double)t.tv_nsec * 1e-9;
}
double b2d_net_now(void) { return clock_of(CLOCK_MONOTONIC); }

static void rand_bytes(unsigned char *to, size_t n) {
	size_t have = 0;
	while (have < n) {
		ssize_t got = getrandom(to + have, n - have, 0);
		if (got > 0) have += (size_t)got;
		else if (errno != EINTR) {
			uint64_t x = (uint64_t)(clock_of(CLOCK_MONOTONIC) * 1e9) ^ (uintptr_t)to;
			while (have < n) { x = x * 0x9E3779B97F4A7C15ull + 1; to[have++] = (unsigned char)(x >> 56); }
		}
	}
}

unsigned long b2d_net_random(void) {
	uint64_t r = 0;
	rand_bytes((unsigned char *)&r, sizeof r);
	return r;
}

/* SipHash-1-3: fast MAC for LAN discovery/handshake cookies and optional unencrypted mode. */
#define ROL64(x, b) (((x) << (b)) | ((x) >> (64 - (b))))
#define SIP_ROUND do { a += b; b = ROL64(b, 13); b ^= a; a = ROL64(a, 32); c += d; d = ROL64(d, 16); d ^= c; a += d; d = ROL64(d, 21); d ^= a; c += b; b = ROL64(b, 17); b ^= c; c = ROL64(c, 32); } while (0)
unsigned long b2d_net_seal(unsigned long k0, unsigned long k1, const unsigned char *p, unsigned long n) {
	uint64_t a = k0 ^ 0x736f6d6570736575ull, b = k1 ^ 0x646f72616e646f6dull, c = k0 ^ 0x6c7967656e657261ull, d = k1 ^ 0x7465646279746573ull, m, last = (uint64_t)n << 56;
	unsigned long i = 0;
	for (; i + 8 <= n; i += 8) { memcpy(&m, p + i, 8); d ^= m; SIP_ROUND; a ^= m; }
	switch (n & 7) {
	case 7: last |= (uint64_t)p[i + 6] << 48; /* fallthrough */
	case 6: last |= (uint64_t)p[i + 5] << 40; /* fallthrough */
	case 5: last |= (uint64_t)p[i + 4] << 32; /* fallthrough */
	case 4: last |= (uint64_t)p[i + 3] << 24; /* fallthrough */
	case 3: last |= (uint64_t)p[i + 2] << 16; /* fallthrough */
	case 2: last |= (uint64_t)p[i + 1] << 8;  /* fallthrough */
	case 1: last |= (uint64_t)p[i];
	case 0: break;
	}
	d ^= last; SIP_ROUND; a ^= last;
	c ^= 0xff; SIP_ROUND; SIP_ROUND; SIP_ROUND;
	return a ^ b ^ c ^ d;
}

/* --- Constant-time X25519 (RFC 7748, TweetNaCl 16-limb GF(2^255-19)) --- */
typedef int64_t fe[16];
static void fe_carry(fe o) {
	for (int i = 0; i < 16; i++) {
		o[i] += (1LL << 16);
		int64_t c = o[i] >> 16;
		o[(i + 1) * (i < 15)] += c - 1 + 37 * (c - 1) * (i == 15);
		o[i] -= c << 16;
	}
}
static void fe_swap(fe p, fe q, int b) {
	int64_t c = ~(int64_t)(b - 1);
	for (int i = 0; i < 16; i++) { int64_t t = c & (p[i] ^ q[i]); p[i] ^= t; q[i] ^= t; }
}
static void fe_from(fe o, const unsigned char *n) {
	for (int i = 0; i < 16; i++) o[i] = (int64_t)n[2 * i] + ((int64_t)n[2 * i + 1] << 8);
	o[15] &= 0x7fff;
}
static void fe_to(unsigned char *o, const fe n) {
	fe t, m;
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
static void fe_add(fe o, const fe a, const fe b) { for (int i = 0; i < 16; i++) o[i] = a[i] + b[i]; }
static void fe_sub(fe o, const fe a, const fe b) { for (int i = 0; i < 16; i++) o[i] = a[i] - b[i]; }
static void fe_mul(fe o, const fe a, const fe b) {
	int64_t t[31] = { 0 };
	for (int i = 0; i < 16; i++) for (int j = 0; j < 16; j++) t[i + j] += a[i] * b[j];
	for (int i = 0; i < 15; i++) t[i] += 38 * t[i + 16];
	for (int i = 0; i < 16; i++) o[i] = t[i];
	fe_carry(o); fe_carry(o);
}
static void fe_sq(fe o, const fe a) { fe_mul(o, a, a); }
static void fe_inv(fe o, const fe i) {
	fe c;
	for (int a = 0; a < 16; a++) c[a] = i[a];
	for (int a = 253; a >= 0; a--) { fe_sq(c, c); if (a != 2 && a != 4) fe_mul(c, c, i); }
	for (int a = 0; a < 16; a++) o[a] = c[a];
}
static void x25519_scalarmult(unsigned char q[32], const unsigned char n[32], const unsigned char p[32]) {
	static const fe _121665 = { 0xdb41, 1 };
	unsigned char z[32];
	fe x, a = { 1 }, b, c = { 0 }, d = { 1 }, e, f;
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
#define ROTL32(v, n) (((v) << (n)) | ((v) >> (32 - (n))))
#define QR(a, b, c, d) do { a += b; d ^= a; d = ROTL32(d, 16); c += d; b ^= c; b = ROTL32(b, 12); a += b; d ^= a; d = ROTL32(d, 8); c += d; b ^= c; b = ROTL32(b, 7); } while (0)

#ifdef __x86_64__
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
static void chacha20_xor_avx2(const unsigned char key[32], uint32_t counter, const unsigned char nonce[12], const unsigned char *in, unsigned char *out, unsigned long n) {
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
	unsigned long i = 0;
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
		unsigned long rem = n - i, k = 0;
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
		unsigned long chunk = n - i < 64 ? n - i : 64;
		if (chunk == 64) {
			for (int k = 0; k < 64; k += 16)
				_mm_storeu_si128((__m128i *)(out + i + k), _mm_xor_si128(_mm_loadu_si128((const __m128i *)(in + i + k)), _mm_loadu_si128((const __m128i *)(blk + k))));
		} else {
			for (unsigned long k = 0; k < chunk; k++) out[i + k] = in[i + k] ^ blk[k];
		}
		i += chunk;
	}
}

static void chacha20_xor(const unsigned char key[32], uint32_t counter, const unsigned char nonce[12], const unsigned char *in, unsigned char *out, unsigned long n) {
	static int has_avx2 = -1;
	if (has_avx2 < 0) has_avx2 = __builtin_cpu_supports("avx2") != 0;
	if (has_avx2 && n >= 192) { chacha20_xor_avx2(key, counter, nonce, in, out, n); return; }
	unsigned char blk[64];
	unsigned long i = 0;
	while (i + 64 <= n) {
		chacha20_block(key, counter++, nonce, blk);
		for (int k = 0; k < 64; k += 16)
			_mm_storeu_si128((__m128i *)(out + i + k), _mm_xor_si128(_mm_loadu_si128((const __m128i *)(in + i + k)), _mm_loadu_si128((const __m128i *)(blk + k))));
		i += 64;
	}
	if (i < n) {
		chacha20_block(key, counter, nonce, blk);
		for (unsigned long k = 0; i + k < n; k++) out[i + k] = in[i + k] ^ blk[k];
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
		QR(x[0], x[4], x[8], x[12]); QR(x[1], x[5], x[9], x[13]); QR(x[2], x[6], x[10], x[14]); QR(x[3], x[7], x[11], x[15]);
		QR(x[0], x[5], x[10], x[15]); QR(x[1], x[6], x[11], x[12]); QR(x[2], x[7], x[8], x[13]); QR(x[3], x[4], x[9], x[14]);
	}
	for (int i = 0; i < 16; i++) store32_le(out + i * 4, x[i] + s[i]);
}
static void chacha20_xor(const unsigned char key[32], uint32_t counter, const unsigned char nonce[12], const unsigned char *in, unsigned char *out, unsigned long n) {
	unsigned char blk[64];
	unsigned long i = 0;
	while (i < n) {
		chacha20_block(key, counter++, nonce, blk);
		unsigned long chunk = n - i < 64 ? n - i : 64;
		for (unsigned long k = 0; k < chunk; k++) out[i + k] = in[i + k] ^ blk[k];
		i += chunk;
	}
}
#endif

#ifdef __SIZEOF_INT128__
/* 64-bit 3-limb Poly1305: 6 multiplies per 16-byte block instead of 25. */
typedef struct { uint64_t r0, r1, s1, h0, h1, h2, pad0, pad1; unsigned char buf[16]; unsigned long left; } Poly;
static void poly_init(Poly *st, const unsigned char key[32]) {
	memset(st, 0, sizeof *st);
	st->r0 = load64_le(key + 0) & 0x0ffffffc0fffffffULL;
	st->r1 = load64_le(key + 8) & 0x0ffffffc0ffffffcULL;
	st->s1 = st->r1 + (st->r1 >> 2);
	st->pad0 = load64_le(key + 16);
	st->pad1 = load64_le(key + 24);
}
static inline void poly_block(Poly *st, const unsigned char m[16], uint64_t hibit) {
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
static void poly_update(Poly *st, const unsigned char *m, unsigned long n) {
	while (n > 0) {
		if (st->left == 0 && n >= 16) { poly_block(st, m, 1ULL); m += 16; n -= 16; continue; }
		unsigned long take = 16 - st->left;
		if (take > n) take = n;
		memcpy(st->buf + st->left, m, take);
		st->left += take; m += take; n -= take;
		if (st->left == 16) { poly_block(st, st->buf, 1ULL); st->left = 0; }
	}
}
static void poly_pad16(Poly *st) {
	if (st->left) {
		memset(st->buf + st->left, 0, 16 - st->left);
		poly_block(st, st->buf, 1ULL);
		st->left = 0;
	}
}
static void poly_finish(Poly *st, unsigned char mac[16]) {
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
typedef struct { uint32_t r[5], h[5], pad[4]; unsigned char buf[16]; unsigned long left; } Poly;
static void poly_init(Poly *st, const unsigned char key[32]) {
	memset(st, 0, sizeof *st);
	st->r[0] = (load32_le(key + 0)) & 0x3ffffffu;
	st->r[1] = (load32_le(key + 3) >> 2) & 0x3ffff03u;
	st->r[2] = (load32_le(key + 6) >> 4) & 0x3ffc0ffu;
	st->r[3] = (load32_le(key + 9) >> 6) & 0x3f03fffu;
	st->r[4] = (load32_le(key + 12) >> 8) & 0x00fffffu;
	for (int i = 0; i < 4; i++) st->pad[i] = load32_le(key + 16 + i * 4);
}
static void poly_block(Poly *st, const unsigned char m[16], uint32_t hibit) {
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
static void poly_update(Poly *st, const unsigned char *m, unsigned long n) {
	while (n > 0) {
		if (st->left == 0 && n >= 16) { poly_block(st, m, 1u << 24); m += 16; n -= 16; continue; }
		unsigned long take = 16 - st->left;
		if (take > n) take = n;
		memcpy(st->buf + st->left, m, take);
		st->left += take; m += take; n -= take;
		if (st->left == 16) { poly_block(st, st->buf, 1u << 24); st->left = 0; }
	}
}
static void poly_pad16(Poly *st) {
	if (st->left) {
		unsigned char zero[16] = { 0 };
		poly_update(st, zero, 16 - st->left);
	}
}
static void poly_finish(Poly *st, unsigned char mac[16]) {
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

static void aead_tag(const unsigned char otk[32], const unsigned char *aad, unsigned long aad_len, const unsigned char *ct, unsigned long ct_len, unsigned char tag[16]) {
	Poly st;
	unsigned char lens[16];
	poly_init(&st, otk);
	if (aad_len) { poly_update(&st, aad, aad_len); poly_pad16(&st); }
	if (ct_len) { poly_update(&st, ct, ct_len); poly_pad16(&st); }
	store64_le(lens, aad_len);
	store64_le(lens + 8, ct_len);
	poly_update(&st, lens, 16);
	poly_finish(&st, tag);
}

void b2d_net_keypair(unsigned char *priv, unsigned long pn, unsigned char *pub, unsigned long bn) {
	static const unsigned char BASE[32] = { 9 };
	if (pn < 32 || bn < 32) return;
	rand_bytes(priv, 32);
	priv[0] &= 248;
	priv[31] = (unsigned char)((priv[31] & 127) | 64);
	x25519_scalarmult(pub, priv, BASE);
}
void b2d_net_shared(const unsigned char *priv, unsigned long pn, const unsigned char *peer_pub, unsigned long bn, unsigned long nonce, unsigned char *out_key, unsigned long on) {
	unsigned char ss[32], n12[12] = { 'b', '2', 'd', 'K' }, blk[64];
	if (pn < 32 || bn < 32 || on < 32) return;
	x25519_scalarmult(ss, priv, peer_pub);
	store64_le(n12 + 4, nonce);
	chacha20_block(ss, 0, n12, blk);
	memcpy(out_key, blk, 32);
}
void b2d_net_encrypt(const unsigned char *key, unsigned long kn, unsigned long side, unsigned long pkt_id, const unsigned char *aad, unsigned long aad_len, const unsigned char *plain, unsigned long plen, unsigned char *out, unsigned long on) {
	unsigned char nonce[12], otk[64];
	if (kn < 32 || on < plen + 16) return;
	store32_le(nonce, (uint32_t)side);
	store64_le(nonce + 4, pkt_id);
	chacha20_block(key, 0, nonce, otk);
	chacha20_xor(key, 1, nonce, plain, out, plen);
	aead_tag(otk, aad, aad_len, out, plen, out + plen);
}
int b2d_net_decrypt(const unsigned char *key, unsigned long kn, unsigned long side, unsigned long pkt_id, const unsigned char *aad, unsigned long aad_len, const unsigned char *ct, unsigned long total_len, unsigned char *plain, unsigned long pn) {
	unsigned char nonce[12], otk[64], want[16], diff = 0;
	if (kn < 32 || total_len < 16 || pn < total_len - 16) return 0;
	unsigned long clen = total_len - 16;
	store32_le(nonce, (uint32_t)side);
	store64_le(nonce + 4, pkt_id);
	chacha20_block(key, 0, nonce, otk);
	aead_tag(otk, aad, aad_len, ct, clen, want);
	for (int i = 0; i < 16; i++) diff |= want[i] ^ ct[clen + (unsigned long)i];
	if (diff != 0) return 0;
	chacha20_xor(key, 1, nonce, ct, plain, clen);
	return 1;
}

/* --- Address helpers: dual-stack IPv4 + synthetic IPv6 handles (0xFF000001..0xFF0000FF) --- */
static int is_v4_mapped(const struct in6_addr *a) {
	static const unsigned char pfx[12] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xff, 0xff };
	return memcmp(a->s6_addr, pfx, 12) == 0;
}
static int is_v6_loopback(const struct in6_addr *a) {
	static const unsigned char lo[16] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1 };
	return memcmp(a->s6_addr, lo, 16) == 0;
}
static unsigned intern_v6(Net *n, const struct in6_addr *a) {
	if (is_v4_mapped(a)) {
		uint32_t v4;
		memcpy(&v4, a->s6_addr + 12, 4);
		return ntohl(v4);
	}
	for (unsigned i = 0; i < n->n_v6; i++) if (memcmp(&n->v6_peers[i], a, 16) == 0) return 0xFF000000u | (i + 1);
	if (n->n_v6 >= MAX_V6) return 0;
	n->v6_peers[n->n_v6] = *a;
	return 0xFF000000u | (++n->n_v6);
}
static int fill_sockaddr(Net *n, unsigned ip, unsigned port, struct sockaddr_storage *ss, socklen_t *len) {
	memset(ss, 0, sizeof *ss);
	if (n->v6) {
		struct sockaddr_in6 *s6 = (struct sockaddr_in6 *)ss;
		s6->sin6_family = AF_INET6;
		s6->sin6_port = htons((uint16_t)port);
		if ((ip & 0xFF000000u) == 0xFF000000u && (ip & 0xFFFFFFu) >= 1 && (ip & 0xFFFFFFu) <= n->n_v6) {
			s6->sin6_addr = n->v6_peers[(ip & 0xFFFFFFu) - 1];
			if (n->bad.here && !is_v6_loopback(&s6->sin6_addr)) return 0;
		} else {
			if (n->bad.here && (ip >> 24) != 127) return 0;
			s6->sin6_addr.s6_addr[10] = 0xff;
			s6->sin6_addr.s6_addr[11] = 0xff;
			uint32_t v4 = htonl(ip);
			memcpy(s6->sin6_addr.s6_addr + 12, &v4, 4);
		}
		*len = sizeof *s6;
		return 1;
	}
	if ((ip & 0xFF000000u) == 0xFF000000u) return 0;
	if (n->bad.here && (ip >> 24) != 127) return 0;
	struct sockaddr_in *s4 = (struct sockaddr_in *)ss;
	s4->sin_family = AF_INET;
	s4->sin_port = htons((uint16_t)port);
	s4->sin_addr.s_addr = htonl(ip);
	*len = sizeof *s4;
	return 1;
}

static float number(const char *s, const char *name, float most) {
	size_t n = strlen(name);
	for (; s && *s; s = strchr(s, ',') ? strchr(s, ',') + 1 : 0) {
		float v;
		if (strncmp(s, name, n) || s[n] != '=') continue;
		v = strtof(s + n + 1, 0);
		return v > 0 ? v < most ? v : most : 0;
	}
	return 0;
}
static Bad wanted(void) {
	const char *s = SDL_getenv("B2D_NET"), *here = s ? strstr(s, "here") : 0;
	Bad b = { number(s, "loss", 100) / 100, number(s, "double", 100) / 100, number(s, "harm", 100) / 100, number(s, "delay", 10000) / 1000,
		number(s, "jitter", 10000) / 1000, number(s, "rate", 1e6f) * 1000, here != 0 };
	return b;
}
static int is_bad(const Bad *b) { return b->loss > 0 || b->twice > 0 || b->harm > 0 || b->delay > 0 || b->jitter > 0 || b->rate > 0; }

/* Open a dual-stack IPv6+IPv4 UDP socket (falling back to IPv4-only if IPv6 is disabled). */
unsigned long b2d_net_open(unsigned port, unsigned many, unsigned *got, int *why) {
	Bad bad = wanted();
	int yes = 1, no = 0, room = 4 << 20, done = 0, v6 = 1;
	int fd = socket(AF_INET6, SOCK_DGRAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
	if (fd >= 0) {
		if (setsockopt(fd, IPPROTO_IPV6, IPV6_V6ONLY, &no, sizeof no) != 0) { close(fd); fd = -1; }
	}
	if (fd < 0) {
		v6 = 0;
		fd = socket(AF_INET, SOCK_DGRAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
	}
	*why = errno;
	if (fd < 0) return 0;
	setsockopt(fd, SOL_SOCKET, SO_BROADCAST, &yes, sizeof yes);
	setsockopt(fd, SOL_SOCKET, SO_TIMESTAMPNS, &yes, sizeof yes);
	setsockopt(fd, SOL_SOCKET, SO_RCVBUF, &room, sizeof room);
	setsockopt(fd, SOL_SOCKET, SO_SNDBUF, &room, sizeof room);
	unsigned bound_port = 0;
	if (v6) {
		struct sockaddr_in6 at = { .sin6_family = AF_INET6, .sin6_addr = in6addr_any };
		socklen_t size = sizeof at;
		for (unsigned i = 0; !done && i <= many; i++) {
			at.sin6_port = i < many ? htons((uint16_t)(port + i)) : 0;
			done = !bind(fd, (struct sockaddr *)&at, sizeof at);
		}
		*why = errno;
		if (!done || getsockname(fd, (struct sockaddr *)&at, &size)) { close(fd); return 0; }
		bound_port = ntohs(at.sin6_port);
	} else {
		struct sockaddr_in at = { .sin_family = AF_INET, .sin_addr.s_addr = htonl(bad.here ? INADDR_LOOPBACK : INADDR_ANY) };
		socklen_t size = sizeof at;
		for (unsigned i = 0; !done && i <= many; i++) {
			at.sin_port = i < many ? htons((uint16_t)(port + i)) : 0;
			done = !bind(fd, (struct sockaddr *)&at, sizeof at);
		}
		*why = errno;
		if (!done || getsockname(fd, (struct sockaddr *)&at, &size)) { close(fd); return 0; }
		bound_port = ntohs(at.sin_port);
	}
	Net *n = calloc(1, sizeof *n);
	if (!n) { close(fd); return 0; }
	n->fd = fd;
	n->v6 = v6;
	*got = n->port = bound_port;
	n->bad = bad;
	n->is_bad = is_bad(&n->bad);
	n->dice = b2d_net_random();
	return (unsigned long)n;
}

/* Resolve an IPv4, IPv6 (`[::1]:28700` or `::1`), or DNS hostname (`play.example.com:28700`) address. */
int b2d_net_resolve(unsigned long net, const char *text, unsigned long len, unsigned *out_ip, unsigned *out_port) {
	Net *n = (Net *)net;
	char buf[280], host[260], port_s[16] = { 0 };
	while (len > 0 && (text[0] == ' ' || text[0] == '\t')) { text++; len--; }
	while (len > 0 && (text[len - 1] == ' ' || text[len - 1] == '\t')) len--;
	if (!len || len >= sizeof buf) return 0;
	memcpy(buf, text, len);
	buf[len] = 0;
	unsigned parsed_port = 0;
	int explicit_v6 = 0;
	if (buf[0] == '[') {
		char *end = strchr(buf, ']');
		if (!end || end == buf + 1) return 0;
		size_t hl = (size_t)(end - (buf + 1));
		if (hl >= sizeof host) return 0;
		memcpy(host, buf + 1, hl); host[hl] = 0;
		explicit_v6 = 1;
		if (end[1] == ':') {
			long p = strtol(end + 2, 0, 10);
			if (p <= 0 || p > 65535) return 0;
			parsed_port = (unsigned)p;
		} else if (end[1] != 0) return 0;
	} else {
		const char *first_colon = strchr(buf, ':'), *last_colon = strrchr(buf, ':');
		if (first_colon && first_colon != last_colon) {
			/* Bare IPv6 address with no port. */
			if (len >= sizeof host) return 0;
			memcpy(host, buf, len + 1);
			explicit_v6 = 1;
		} else if (first_colon) {
			size_t hl = (size_t)(first_colon - buf);
			if (!hl || hl >= sizeof host) return 0;
			memcpy(host, buf, hl); host[hl] = 0;
			char *e = 0;
			long p = strtol(first_colon + 1, &e, 10);
			if (!e || *e != 0 || p <= 0 || p > 65535) return 0;
			parsed_port = (unsigned)p;
		} else {
			if (len >= sizeof host) return 0;
			memcpy(host, buf, len + 1);
		}
	}
	struct addrinfo hints = { .ai_family = explicit_v6 ? AF_INET6 : (n->v6 ? AF_UNSPEC : AF_INET), .ai_socktype = SOCK_DGRAM };
	struct addrinfo *res = 0, *pick = 0;
	if (parsed_port) snprintf(port_s, sizeof port_s, "%u", parsed_port);
	if (getaddrinfo(host, parsed_port ? port_s : 0, &hints, &res) != 0 || !res) return 0;
	for (struct addrinfo *a = res; a; a = a->ai_next) {
		if (!pick) pick = a;
		if (!explicit_v6 && a->ai_family == AF_INET) { pick = a; break; }
		if (explicit_v6 && a->ai_family == AF_INET6) { pick = a; break; }
	}
	unsigned ip = 0;
	if (pick->ai_family == AF_INET) {
		ip = ntohl(((struct sockaddr_in *)pick->ai_addr)->sin_addr.s_addr);
	} else if (pick->ai_family == AF_INET6 && n->v6) {
		ip = intern_v6(n, &((struct sockaddr_in6 *)pick->ai_addr)->sin6_addr);
	}
	freeaddrinfo(res);
	if (!ip) return 0;
	*out_ip = ip;
	*out_port = parsed_port;
	return 1;
}

unsigned long b2d_net_show(unsigned long net, unsigned ip, unsigned port, char *to, unsigned long cap) {
	Net *n = (Net *)net;
	char tmp[96];
	int len = 0;
	if ((ip & 0xFF000000u) == 0xFF000000u && (ip & 0xFFFFFFu) >= 1 && (ip & 0xFFFFFFu) <= n->n_v6) {
		char v6s[INET6_ADDRSTRLEN];
		if (!inet_ntop(AF_INET6, &n->v6_peers[(ip & 0xFFFFFFu) - 1], v6s, sizeof v6s)) return 0;
		len = port ? snprintf(tmp, sizeof tmp, "[%s]:%u", v6s, port) : snprintf(tmp, sizeof tmp, "[%s]", v6s);
	} else {
		len = port ? snprintf(tmp, sizeof tmp, "%u.%u.%u.%u:%u", ip >> 24, (ip >> 16) & 255, (ip >> 8) & 255, ip & 255, port)
			: snprintf(tmp, sizeof tmp, "%u.%u.%u.%u", ip >> 24, (ip >> 16) & 255, (ip >> 8) & 255, ip & 255);
	}
	if (len <= 0) return 0;
	unsigned long out = (unsigned long)len < cap ? (unsigned long)len : cap;
	memcpy(to, tmp, out);
	return out;
}

static float dice(Net *n) {
	uint64_t z = n->dice += 0x9E3779B97F4A7C15ull;
	z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
	z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
	return (float)((z ^ (z >> 31)) >> 40) / 16777216.0f;
}

static void send_all(Net *n, const unsigned char *from, unsigned long size, const Slip *list, unsigned long count) {
	struct mmsghdr m[BATCH];
	struct iovec v[BATCH];
	struct sockaddr_storage to[BATCH];
	unsigned long i = 0;
	while (i < count) {
		unsigned k = 0;
		int sent;
		unsigned long advanced = 0;
		for (; k < BATCH && i + advanced < count; advanced++) {
			const Slip *s = list + i + advanced;
			socklen_t slen = 0;
			int fits = s->at <= size && s->len <= size - s->at;
			if (!fill_sockaddr(n, s->ip, s->port, &to[k], &slen)) continue;
			v[k] = (struct iovec){ (void *)(from + (fits ? s->at : 0)), fits ? s->len : 0 };
			m[k].msg_hdr = (struct msghdr){ .msg_name = to + k, .msg_namelen = slen, .msg_iov = v + k, .msg_iovlen = 1 };
			m[k].msg_len = 0;
			k++;
		}
		if (k == 0) { i += advanced; continue; }
		sent = sendmmsg(n->fd, m, k, 0);
		if (sent > 0) i += (unsigned)sent == k ? advanced : (unsigned)sent;
		else if (errno == EAGAIN || errno == EWOULDBLOCK || errno == ENOBUFS) return;
		else if (errno != EINTR) i++;
	}
}

static void later(Net *n, double due, const unsigned char *data, const Slip *s) {
	unsigned i = n->n_late;
	Late l = { due, s->ip, s->port, s->len, 0 };
	if (!n->late) n->late = malloc(QUEUE * sizeof *n->late);
	if (!n->late || i == QUEUE || !(l.data = malloc(s->len + 1))) return;
	memcpy(l.data, data, s->len);
	n->n_late++;
	for (; i && n->late[(i - 1) / 2].due > due; i = (i - 1) / 2) n->late[i] = n->late[(i - 1) / 2];
	n->late[i] = l;
}
static void on_time(Net *n, double now) {
	while (n->n_late && n->late[0].due <= now) {
		Late out = n->late[0], l = n->late[--n->n_late];
		Slip s = { out.ip, out.port, 0, out.len, 0 };
		unsigned i = 0, k;
		for (; (k = i * 2 + 1) < n->n_late; i = k) {
			if (k + 1 < n->n_late && n->late[k + 1].due < n->late[k].due) k++;
			if (n->late[k].due >= l.due) break;
			n->late[i] = n->late[k];
		}
		if (n->n_late) n->late[i] = l;
		send_all(n, out.data, out.len, &s, 1);
		free(out.data);
	}
}

void b2d_net_give(unsigned long net, const unsigned char *from, unsigned long size, const Slip *list, unsigned long count) {
	Net *n = (Net *)net;
	double now;
	if (!n->is_bad) { send_all(n, from, size, list, count); return; }
	now = b2d_net_now();
	for (unsigned long i = 0; i < count; i++) {
		const Slip *s = list + i;
		if (s->at > size || s->len > size - s->at) continue;
		for (int k = 0; k < 2; k++) {
			double due = now + n->bad.delay + n->bad.jitter * dice(n);
			unsigned char copy[SLOT];
			if (k && dice(n) >= n->bad.twice) break;
			if (n->bad.rate > 0) {
				if (n->free_at < now) n->free_at = now;
				if (n->free_at > now + 0.1) continue;
				n->free_at += (float)(s->len + 28) / n->bad.rate;
				due += n->free_at - now;
			}
			if (dice(n) < n->bad.loss || s->len > SLOT) continue;
			memcpy(copy, from + s->at, s->len);
			if (s->len && dice(n) < n->bad.harm) copy[(unsigned)(dice(n) * (float)s->len) % s->len] ^= (unsigned char)(1 << (int)(dice(n) * 8));
			later(n, due, copy, s);
		}
	}
	on_time(n, now);
}

unsigned long b2d_net_take(unsigned long net, unsigned char *to, unsigned long size, Slip *list, unsigned long count) {
	Net *n = (Net *)net;
	struct mmsghdr m[BATCH];
	struct iovec v[BATCH];
	struct sockaddr_storage from[BATCH];
	union { struct cmsghdr h; char room[CMSG_SPACE(sizeof(struct timespec))]; } c[BATCH];
	unsigned k = 0, out = 0;
	double now = b2d_net_now();
	int got;
	if (n->is_bad) on_time(n, now);
	for (; k < BATCH && k < count && (k + 1ul) * SLOT <= size; k++) {
		v[k] = (struct iovec){ to + k * SLOT, SLOT };
		m[k].msg_hdr = (struct msghdr){ .msg_name = from + k, .msg_namelen = sizeof from[k], .msg_iov = v + k, .msg_iovlen = 1, .msg_control = c + k, .msg_controllen = sizeof c[k] };
		m[k].msg_len = 0;
	}
	do got = recvmmsg(n->fd, m, k, MSG_DONTWAIT, 0); while (got < 0 && errno == EINTR);
	if (got <= 0) return 0;
	double apart = now - clock_of(CLOCK_REALTIME);
	for (int i = 0; i < got; i++) {
		struct cmsghdr *h = CMSG_FIRSTHDR(&m[i].msg_hdr);
		double when = now;
		if (h && h->cmsg_level == SOL_SOCKET && h->cmsg_type == SCM_TIMESTAMPNS) {
			struct timespec t;
			memcpy(&t, CMSG_DATA(h), sizeof t);
			when = (double)t.tv_sec + (double)t.tv_nsec * 1e-9 + apart;
			if (!(when <= now && when > now - 5)) when = now;
		}
		unsigned ip = 0, port = 0;
		if (from[i].ss_family == AF_INET) {
			struct sockaddr_in *s4 = (struct sockaddr_in *)&from[i];
			ip = ntohl(s4->sin_addr.s_addr);
			port = ntohs(s4->sin_port);
		} else if (from[i].ss_family == AF_INET6) {
			struct sockaddr_in6 *s6 = (struct sockaddr_in6 *)&from[i];
			ip = intern_v6(n, &s6->sin6_addr);
			port = ntohs(s6->sin6_port);
		}
		if (!ip) continue;
		list[out++] = (Slip){ ip, port, (unsigned)i * SLOT, m[i].msg_hdr.msg_flags & MSG_TRUNC ? 0 : m[i].msg_len, when };
	}
	return out;
}

void b2d_net_bad(unsigned long net, const Bad *b) {
	Net *n = (Net *)net;
	n->bad = *b;
	n->is_bad = is_bad(b) || n->n_late;
}

unsigned long b2d_net_cards(unsigned long net, Card *to, unsigned long cap) {
	Net *n = (Net *)net;
	struct ifaddrs *all, *a;
	unsigned long k = 0;
	if (getifaddrs(&all)) return 0;
	for (a = all; a && k < cap; a = a->ifa_next) {
		const unsigned up = IFF_UP | IFF_RUNNING;
		Card c = { 0 };
		if (!a->ifa_addr || a->ifa_addr->sa_family != AF_INET || (a->ifa_flags & up) != up) continue;
		c.here = (a->ifa_flags & IFF_LOOPBACK) != 0;
		if (n->bad.here && !c.here) continue;
		c.ip = ntohl(((struct sockaddr_in *)a->ifa_addr)->sin_addr.s_addr);
		if (a->ifa_netmask) c.mask = ntohl(((struct sockaddr_in *)a->ifa_netmask)->sin_addr.s_addr);
		if (a->ifa_flags & IFF_BROADCAST && c.mask && ~c.mask) c.all = c.ip | ~c.mask;
		to[k++] = c;
	}
	freeifaddrs(all);
	return k;
}

unsigned long b2d_net_near(unsigned long net, unsigned *to, unsigned long cap) {
#ifdef __ANDROID__
	(void)net; (void)to; (void)cap;
	return 0;
#else
	unsigned long k = 0;
	char line[256];
	FILE *f = ((Net *)net)->bad.here ? 0 : fopen("/proc/net/arp", "re");
	if (!f) return 0;
	while (k < cap && fgets(line, sizeof line, f)) {
		unsigned a, b, c, d, kind, flags;
		if (sscanf(line, "%u.%u.%u.%u 0x%x 0x%x", &a, &b, &c, &d, &kind, &flags) == 6 && flags & 2) to[k++] = a << 24 | b << 16 | c << 8 | d;
	}
	fclose(f);
	return k;
#endif
}

void b2d_net_close(unsigned long net) {
	Net *n = (Net *)net;
	on_time(n, 1e300);
	close(n->fd);
	free(n->late);
	free(n);
}
