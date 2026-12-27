/* The network: one UDP socket for each `Net`. It never waits. What the bytes mean is the work of src/net.blood. */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <SDL3/SDL.h>
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/random.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

enum { SLOT = 1280, BATCH = 64, QUEUE = 16384 };

/* One packet on its way: the other side, its place in the bytes, and when it came. */
typedef struct { unsigned ip, port, at, len; double when; } Slip;
typedef struct { unsigned ip, mask, all, here; } Card;
/* How bad the network should be, for tests: parts of one, seconds, and bytes in a second. */
typedef struct { float loss, twice, harm, delay, jitter, rate; unsigned here; } Bad;

typedef struct { double due; unsigned ip, port, len; unsigned char *data; } Late;
typedef struct {
	int fd;
	unsigned port;
	Bad bad;
	int is_bad;
	uint64_t dice;
	double free_at; /* when the slow line has sent all that waits */
	Late *late;     /* packets that wait: a heap, the first one on top */
	unsigned n_late;
} Net;

static double clock_of(clockid_t c) {
	struct timespec t;
	clock_gettime(c, &t);
	return (double)t.tv_sec + (double)t.tv_nsec * 1e-9;
}
double b2d_net_now(void) { return clock_of(CLOCK_MONOTONIC); }

/* Numbers that nobody can guess. */
unsigned long b2d_net_random(void) {
	uint64_t r = 0;
	char *to = (char *)&r;
	size_t have = 0;
	while (have < sizeof r) {
		ssize_t n = getrandom(to + have, sizeof r - have, 0);
		if (n > 0) have += (size_t)n;
		else if (errno != EINTR) { r ^= (uint64_t)(clock_of(CLOCK_MONOTONIC) * 1e9) * 0x9E3779B97F4A7C15ull ^ (uint64_t)(uintptr_t)&r; break; }
	}
	return r;
}

/* SipHash-1-3: a short number from the bytes that only somebody with the key can make. */
#define ROL(x, b) (((x) << (b)) | ((x) >> (64 - (b))))
#define ROUND do { a += b; b = ROL(b, 13); b ^= a; a = ROL(a, 32); c += d; d = ROL(d, 16); d ^= c; a += d; d = ROL(d, 21); d ^= a; c += b; b = ROL(b, 17); b ^= c; c = ROL(c, 32); } while (0)
unsigned long b2d_net_seal(unsigned long k0, unsigned long k1, const unsigned char *p, unsigned long n) {
	uint64_t a = k0 ^ 0x736f6d6570736575ull, b = k1 ^ 0x646f72616e646f6dull, c = k0 ^ 0x6c7967656e657261ull, d = k1 ^ 0x7465646279746573ull, m, last = (uint64_t)n << 56;
	unsigned long i = 0;
	for (; i + 8 <= n; i += 8) { memcpy(&m, p + i, 8); d ^= m; ROUND; a ^= m; }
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
	d ^= last; ROUND; a ^= last;
	c ^= 0xff; ROUND; ROUND; ROUND;
	return a ^ b ^ c ^ d;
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
/* B2D_NET=loss=20,delay=100,jitter=30,double=5,harm=1,rate=500,here: parts of a hundred, milliseconds and kilobytes. */
static Bad wanted(void) {
	const char *s = SDL_getenv("B2D_NET"), *here = s ? strstr(s, "here") : 0;
	Bad b = { number(s, "loss", 100) / 100, number(s, "double", 100) / 100, number(s, "harm", 100) / 100, number(s, "delay", 10000) / 1000,
		number(s, "jitter", 10000) / 1000, number(s, "rate", 1e6f) * 1000, here != 0 };
	return b;
}
static int is_bad(const Bad *b) { return b->loss > 0 || b->twice > 0 || b->harm > 0 || b->delay > 0 || b->jitter > 0 || b->rate > 0; }

/* A socket on the first free port of `many`, else on any port. Returns 0 and the reason in `why`. */
unsigned long b2d_net_open(unsigned port, unsigned many, unsigned *got, int *why) {
	Bad bad = wanted();
	struct sockaddr_in at = { .sin_family = AF_INET, .sin_addr.s_addr = htonl(bad.here ? INADDR_LOOPBACK : INADDR_ANY) };
	socklen_t size = sizeof at;
	int yes = 1, room = 4 << 20, done = 0;
	Net *n;
	int fd = socket(AF_INET, SOCK_DGRAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
	*why = errno;
	if (fd < 0) return 0;
	setsockopt(fd, SOL_SOCKET, SO_BROADCAST, &yes, sizeof yes);
	/* The kernel writes down when a packet came, so a slow frame does not make the ping longer. */
	setsockopt(fd, SOL_SOCKET, SO_TIMESTAMPNS, &yes, sizeof yes);
	setsockopt(fd, SOL_SOCKET, SO_RCVBUF, &room, sizeof room);
	setsockopt(fd, SOL_SOCKET, SO_SNDBUF, &room, sizeof room);
	for (unsigned i = 0; !done && i <= many; i++) {
		at.sin_port = i < many ? htons((uint16_t)(port + i)) : 0;
		done = !bind(fd, (struct sockaddr *)&at, sizeof at);
	}
	*why = errno;
	if (!done || getsockname(fd, (struct sockaddr *)&at, &size) || !(n = calloc(1, sizeof *n))) { close(fd); return 0; }
	n->fd = fd;
	*got = n->port = ntohs(at.sin_port);
	n->bad = bad;
	n->is_bad = is_bad(&n->bad);
	n->dice = b2d_net_random();
	return (unsigned long)n;
}

/* 0 to 1 */
static float dice(Net *n) {
	uint64_t z = n->dice += 0x9E3779B97F4A7C15ull;
	z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
	z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
	return (float)((z ^ (z >> 31)) >> 40) / 16777216.0f;
}

/* Send packets in one call. What does not go now is lost, as it can be on each network. */
static void send_all(Net *n, const unsigned char *from, unsigned long size, const Slip *list, unsigned long count) {
	struct mmsghdr m[BATCH];
	struct iovec v[BATCH];
	struct sockaddr_in to[BATCH];
	unsigned long i = 0;
	while (i < count) {
		unsigned k = 0;
		int sent;
		for (; k < BATCH && i + k < count; k++) {
			const Slip *s = list + i + k;
			int fits = s->at <= size && s->len <= size - s->at;
			to[k] = (struct sockaddr_in){ .sin_family = AF_INET, .sin_port = htons((uint16_t)s->port), .sin_addr.s_addr = htonl(s->ip) };
			v[k] = (struct iovec){ (void *)(from + (fits ? s->at : 0)), fits ? s->len : 0 };
			m[k].msg_hdr = (struct msghdr){ .msg_name = to + k, .msg_namelen = sizeof to[k], .msg_iov = v + k, .msg_iovlen = 1 };
			m[k].msg_len = 0;
		}
		sent = sendmmsg(n->fd, m, k, 0);
		if (sent > 0) i += (unsigned)sent;
		else if (errno == EAGAIN || errno == EWOULDBLOCK || errno == ENOBUFS) return;
		else if (errno != EINTR) i++; /* This one has no way there. The others may have one. */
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
/* Send what has waited long enough. */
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
				/* A slow line sends one packet after the other. Its queue holds 100 ms. */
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

/* Take packets that came: each has a place of SLOT bytes. A packet that is larger is not one of ours. */
unsigned long b2d_net_take(unsigned long net, unsigned char *to, unsigned long size, Slip *list, unsigned long count) {
	Net *n = (Net *)net;
	struct mmsghdr m[BATCH];
	struct iovec v[BATCH];
	struct sockaddr_in from[BATCH];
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
			/* Somebody may have set the clock of the computer in between. */
			if (!(when <= now && when > now - 5)) when = now;
		}
		list[out++] = (Slip){ ntohl(from[i].sin_addr.s_addr), ntohs(from[i].sin_port), (unsigned)i * SLOT, m[i].msg_hdr.msg_flags & MSG_TRUNC ? 0 : m[i].msg_len, when };
	}
	return out;
}

void b2d_net_bad(unsigned long net, const Bad *b) {
	Net *n = (Net *)net;
	n->bad = *b;
	n->is_bad = is_bad(b) || n->n_late;
}

/* The cards of this computer that work now, for IPv4. */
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

/* The devices that this computer spoke to on its cables and its Wi-Fi. Android does not tell them. */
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
	/* The last words go out now, also those that a test holds back. */
	on_time(n, 1e300);
	close(n->fd);
	free(n->late);
	free(n);
}
