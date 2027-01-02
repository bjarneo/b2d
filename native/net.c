/* The network: one dual-stack UDP socket for each `Net`, plus X25519 key exchange and ChaCha20-Poly1305 AEAD. */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <SDL3/SDL.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <bcrypt.h>
#ifndef SIO_UDP_CONNRESET
#define SIO_UDP_CONNRESET _WSAIOW(IOC_VENDOR, 12)
#endif
typedef SOCKET b2d_sock_t;
#define B2D_BAD_SOCK INVALID_SOCKET
#define b2d_sock_close(s) closesocket(s)
#define b2d_sock_err() WSAGetLastError()
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/random.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>
typedef int b2d_sock_t;
#define B2D_BAD_SOCK (-1)
#define b2d_sock_close(s) close(s)
#define b2d_sock_err() errno
#endif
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
	b2d_sock_t fd;
	int v6;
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

#ifdef _WIN32
static void wsa_init(void) {
	static int started;
	if (!started) { WSADATA w; if (WSAStartup(MAKEWORD(2, 2), &w) == 0) started = 1; }
}
double b2d_net_now(void) { return (double)SDL_GetTicksNS() * 1e-9; }
static void rand_bytes(unsigned char *to, size_t n) {
	if (BCryptGenRandom(NULL, to, (ULONG)n, BCRYPT_USE_SYSTEM_PREFERRED_RNG) != 0) {
		uint64_t x = SDL_GetTicksNS() ^ (uintptr_t)to;
		for (size_t i = 0; i < n; i++) { x = x * 0x9E3779B97F4A7C15ull + 1; to[i] = (unsigned char)(x >> 56); }
	}
}
#else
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
#endif

uint64_t b2d_net_random(void) {
	uint64_t r = 0;
	rand_bytes((unsigned char *)&r, sizeof r);
	return r;
}

/* SipHash-1-3: fast MAC for LAN discovery/handshake cookies and optional unencrypted mode. */
#define ROL64(x, b) (((x) << (b)) | ((x) >> (64 - (b))))
#define SIP_ROUND do { a += b; b = ROL64(b, 13); b ^= a; a = ROL64(a, 32); c += d; d = ROL64(d, 16); d ^= c; a += d; d = ROL64(d, 21); d ^= a; c += b; b = ROL64(b, 17); b ^= c; c = ROL64(c, 32); } while (0)
uint64_t b2d_net_seal(uint64_t k0, uint64_t k1, const unsigned char *p, size_t n) {
	uint64_t a = k0 ^ 0x736f6d6570736575ull, b = k1 ^ 0x646f72616e646f6dull, c = k0 ^ 0x6c7967656e657261ull, d = k1 ^ 0x7465646279746573ull, m, last = (uint64_t)n << 56;
	size_t i = 0;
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

#include "crypto.h"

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
/* True when the program that starts the game says that there is no network. Then the game goes on alone. */
static int is_closed(void) {
	const char *s = SDL_getenv("B2D_NET");
	return s && !SDL_strcmp(s, "none");
}
static int is_bad(const Bad *b) { return b->loss > 0 || b->twice > 0 || b->harm > 0 || b->delay > 0 || b->jitter > 0 || b->rate > 0; }

/* Open a dual-stack IPv6+IPv4 UDP socket (falling back to IPv4-only if IPv6 is disabled). */
uint64_t b2d_net_open(unsigned port, unsigned many, unsigned *got, int *why) {
	Bad bad = wanted();
	int yes = 1, no = 0, room = 4 << 20, done = 0, v6 = 1;
	if (is_closed()) {
#ifdef _WIN32
		*why = WSAENETDOWN;
#else
		*why = ENETDOWN;
#endif
		return 0;
	}
#ifdef _WIN32
	wsa_init();
	b2d_sock_t fd = socket(AF_INET6, SOCK_DGRAM, 0);
	if (fd != B2D_BAD_SOCK) {
		if (setsockopt(fd, IPPROTO_IPV6, IPV6_V6ONLY, (const char *)&no, sizeof no) != 0) { b2d_sock_close(fd); fd = B2D_BAD_SOCK; }
	}
	if (fd == B2D_BAD_SOCK) { v6 = 0; fd = socket(AF_INET, SOCK_DGRAM, 0); }
	*why = b2d_sock_err();
	if (fd == B2D_BAD_SOCK) return 0;
	u_long nb = 1;
	ioctlsocket(fd, FIONBIO, &nb);
	/* Without this, a player who left makes the next read fail, although packets of others wait. */
	BOOL tell = FALSE;
	DWORD none = 0;
	WSAIoctl(fd, SIO_UDP_CONNRESET, &tell, sizeof tell, NULL, 0, &none, NULL, NULL);
	setsockopt(fd, SOL_SOCKET, SO_BROADCAST, (const char *)&yes, sizeof yes);
	setsockopt(fd, SOL_SOCKET, SO_RCVBUF, (const char *)&room, sizeof room);
	setsockopt(fd, SOL_SOCKET, SO_SNDBUF, (const char *)&room, sizeof room);
#else
	b2d_sock_t fd = socket(AF_INET6, SOCK_DGRAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
	if (fd >= 0) {
		if (setsockopt(fd, IPPROTO_IPV6, IPV6_V6ONLY, &no, sizeof no) != 0) { b2d_sock_close(fd); fd = B2D_BAD_SOCK; }
	}
	if (fd == B2D_BAD_SOCK) {
		v6 = 0;
		fd = socket(AF_INET, SOCK_DGRAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
	}
	*why = b2d_sock_err();
	if (fd == B2D_BAD_SOCK) return 0;
	setsockopt(fd, SOL_SOCKET, SO_BROADCAST, &yes, sizeof yes);
	setsockopt(fd, SOL_SOCKET, SO_TIMESTAMPNS, &yes, sizeof yes);
	setsockopt(fd, SOL_SOCKET, SO_RCVBUF, &room, sizeof room);
	setsockopt(fd, SOL_SOCKET, SO_SNDBUF, &room, sizeof room);
#endif
	unsigned bound_port = 0;
	if (v6) {
		struct sockaddr_in6 at = { .sin6_family = AF_INET6, .sin6_addr = in6addr_any };
		socklen_t size = sizeof at;
		for (unsigned i = 0; !done && i <= many; i++) {
			at.sin6_port = i < many ? htons((uint16_t)(port + i)) : 0;
			done = !bind(fd, (struct sockaddr *)&at, sizeof at);
		}
		*why = b2d_sock_err();
		if (!done || getsockname(fd, (struct sockaddr *)&at, &size)) { b2d_sock_close(fd); return 0; }
		bound_port = ntohs(at.sin6_port);
	} else {
		struct sockaddr_in at = { .sin_family = AF_INET, .sin_addr.s_addr = htonl(bad.here ? INADDR_LOOPBACK : INADDR_ANY) };
		socklen_t size = sizeof at;
		for (unsigned i = 0; !done && i <= many; i++) {
			at.sin_port = i < many ? htons((uint16_t)(port + i)) : 0;
			done = !bind(fd, (struct sockaddr *)&at, sizeof at);
		}
		*why = b2d_sock_err();
		if (!done || getsockname(fd, (struct sockaddr *)&at, &size)) { b2d_sock_close(fd); return 0; }
		bound_port = ntohs(at.sin_port);
	}
	Net *n = calloc(1, sizeof *n);
	if (!n) { b2d_sock_close(fd); return 0; }
	n->fd = fd;
	n->v6 = v6;
	*got = n->port = bound_port;
	n->bad = bad;
	n->is_bad = is_bad(&n->bad);
	n->dice = b2d_net_random();
	return (uint64_t)(uintptr_t)n;
}

/* Resolve an IPv4, IPv6 (`[::1]:28700` or `::1`), or DNS hostname (`play.example.com:28700`) address. */
int b2d_net_resolve(uint64_t net, const char *text, size_t len, unsigned *out_ip, unsigned *out_port) {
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

uint64_t b2d_net_show(uint64_t net, unsigned ip, unsigned port, char *to, size_t cap) {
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
	uint64_t out = (uint64_t)len < cap ? (uint64_t)len : cap;
	memcpy(to, tmp, out);
	return out;
}

static float dice(Net *n) {
	uint64_t z = n->dice += 0x9E3779B97F4A7C15ull;
	z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
	z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
	return (float)((z ^ (z >> 31)) >> 40) / 16777216.0f;
}

static void send_all(Net *n, const unsigned char *from, size_t size, const Slip *list, size_t count) {
#ifdef _WIN32
	for (size_t i = 0; i < count; i++) {
		const Slip *s = list + i;
		struct sockaddr_storage to;
		socklen_t slen = 0;
		if (!fill_sockaddr(n, s->ip, s->port, &to, &slen)) continue;
		int fits = s->at <= size && s->len <= size - s->at;
		int sent = sendto(n->fd, (const char *)(from + (fits ? s->at : 0)), fits ? (int)s->len : 0, 0, (struct sockaddr *)&to, slen);
		if (sent < 0 && WSAGetLastError() == WSAEWOULDBLOCK) return;
	}
#else
	struct mmsghdr m[BATCH];
	struct iovec v[BATCH];
	struct sockaddr_storage to[BATCH];
	size_t i = 0;
	while (i < count) {
		unsigned k = 0;
		int sent;
		size_t advanced = 0;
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
#endif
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

void b2d_net_give(uint64_t net, const unsigned char *from, size_t size, const Slip *list, size_t count) {
	Net *n = (Net *)net;
	double now;
	if (!n->is_bad) { send_all(n, from, size, list, count); return; }
	now = b2d_net_now();
	for (uint64_t i = 0; i < count; i++) {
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

uint64_t b2d_net_take(uint64_t net, unsigned char *to, size_t size, Slip *list, size_t count) {
	Net *n = (Net *)(uintptr_t)net;
	double now = b2d_net_now();
	if (n->is_bad) on_time(n, now);
#ifdef _WIN32
	unsigned out = 0;
	for (unsigned k = 0; k < BATCH && k < count && (size_t)(k + 1) * SLOT <= size; k++) {
		struct sockaddr_storage from;
		int flen = sizeof from;
		int got = recvfrom(n->fd, (char *)(to + (size_t)k * SLOT), SLOT, 0, (struct sockaddr *)&from, &flen);
		/* A packet that is too long is no packet of ours, and those after it are still good. */
		if (got < 0 && WSAGetLastError() == WSAEMSGSIZE) continue;
		if (got <= 0) break;
		unsigned ip = 0, port = 0;
		if (from.ss_family == AF_INET) {
			struct sockaddr_in *s4 = (struct sockaddr_in *)&from;
			ip = ntohl(s4->sin_addr.s_addr);
			port = ntohs(s4->sin_port);
		} else if (from.ss_family == AF_INET6) {
			struct sockaddr_in6 *s6 = (struct sockaddr_in6 *)&from;
			ip = intern_v6(n, &s6->sin6_addr);
			port = ntohs(s6->sin6_port);
		}
		if (!ip) continue;
		list[out++] = (Slip){ ip, port, k * SLOT, (unsigned)got, now };
	}
	return out;
#else
	struct mmsghdr m[BATCH];
	struct iovec v[BATCH];
	struct sockaddr_storage from[BATCH];
	union { struct cmsghdr h; char room[CMSG_SPACE(sizeof(struct timespec))]; } c[BATCH];
	unsigned k = 0, out = 0;
	int got;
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
#endif
}

void b2d_net_bad(uint64_t net, const Bad *b) {
	Net *n = (Net *)(uintptr_t)net;
	n->bad = *b;
	n->is_bad = is_bad(b) || n->n_late;
}

uint64_t b2d_net_cards(uint64_t net, Card *to, size_t cap) {
	Net *n = (Net *)(uintptr_t)net;
#ifdef _WIN32
	if (cap == 0) return 0;
	ULONG sz = 16384;
	IP_ADAPTER_ADDRESSES *all = malloc(sz);
	if (!all) return 0;
	if (GetAdaptersAddresses(AF_INET, GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER, 0, all, &sz) == ERROR_BUFFER_OVERFLOW) {
		free(all); all = malloc(sz);
	}
	if (!all || GetAdaptersAddresses(AF_INET, GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER, 0, all, &sz) != NO_ERROR) {
		free(all);
		to[0] = (Card){ 0x7F000001u, 0xFF000000u, 0, 1 };
		return 1;
	}
	size_t k = 0;
	for (IP_ADAPTER_ADDRESSES *a = all; a && k < cap; a = a->Next) {
		if (a->OperStatus != IfOperStatusUp) continue;
		int here = a->IfType == IF_TYPE_SOFTWARE_LOOPBACK;
		if (n->bad.here && !here) continue;
		for (IP_ADAPTER_UNICAST_ADDRESS *u = a->FirstUnicastAddress; u && k < cap; u = u->Next) {
			if (!u->Address.lpSockaddr || u->Address.lpSockaddr->sa_family != AF_INET) continue;
			unsigned ip = ntohl(((struct sockaddr_in *)u->Address.lpSockaddr)->sin_addr.s_addr);
			unsigned mask = u->OnLinkPrefixLength >= 32 ? 0xFFFFFFFFu : u->OnLinkPrefixLength == 0 ? 0u : (~0u << (32 - u->OnLinkPrefixLength));
			to[k++] = (Card){ ip, mask, (!here && mask && ~mask) ? (ip | ~mask) : 0, (unsigned)here };
		}
	}
	free(all);
	return (uint64_t)k;
#else
	struct ifaddrs *all, *a;
	size_t k = 0;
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
	return (uint64_t)k;
#endif
}

uint64_t b2d_net_near(uint64_t net, unsigned *to, size_t cap) {
#if defined(__ANDROID__) || defined(_WIN32)
	(void)net; (void)to; (void)cap;
	return 0;
#else
	size_t k = 0;
	char line[256];
	FILE *f = ((Net *)(uintptr_t)net)->bad.here ? 0 : fopen("/proc/net/arp", "re");
	if (!f) return 0;
	while (k < cap && fgets(line, sizeof line, f)) {
		unsigned a, b, c, d, kind, flags;
		if (sscanf(line, "%u.%u.%u.%u 0x%x 0x%x", &a, &b, &c, &d, &kind, &flags) == 6 && flags & 2) to[k++] = a << 24 | b << 16 | c << 8 | d;
	}
	fclose(f);
	return (uint64_t)k;
#endif
}

void b2d_net_close(uint64_t net) {
	Net *n = (Net *)(uintptr_t)net;
	on_time(n, 1e300);
	b2d_sock_close(n->fd);
	free(n->late);
	free(n);
}
