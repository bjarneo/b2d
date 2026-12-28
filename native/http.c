/* Non-blocking background HTTP/1.1 + HTTPS client for b2d (leaderboards, lobbies, patches, webhooks).
   Uses SDL_Thread + POSIX/Winsock2 TCP sockets, with dynamic OpenSSL (dlopen) for HTTPS TLS 1.2/1.3 + SNI. */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <SDL3/SDL.h>
#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
typedef SOCKET http_sock_t;
#define HTTP_BAD_SOCK INVALID_SOCKET
#define http_close(s) closesocket(s)
#else
#include <dlfcn.h>
#include <errno.h>
#include <netdb.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
typedef int http_sock_t;
#define HTTP_BAD_SOCK (-1)
#define http_close(s) close(s)
#endif

/* Dynamic OpenSSL 3 / 1.1 loader so HTTPS works without compile-time -lssl. */
typedef void *(*fn_tls_method)(void);
typedef void *(*fn_ctx_new)(const void *);
typedef void (*fn_ctx_free)(void *);
typedef int (*fn_ctx_def_paths)(void *);
typedef void (*fn_ctx_verify)(void *, int, void *);
typedef void *(*fn_ssl_new)(void *);
typedef void (*fn_ssl_free)(void *);
typedef int (*fn_ssl_set_fd)(void *, int);
typedef long (*fn_ssl_ctrl)(void *, int, long, void *);
typedef int (*fn_ssl_connect)(void *);
typedef int (*fn_ssl_read)(void *, void *, int);
typedef int (*fn_ssl_write)(void *, const void *, int);
typedef int (*fn_ssl_shutdown)(void *);

static struct {
	int tried, ok;
	fn_tls_method tls_client;
	fn_ctx_new ctx_new;
	fn_ctx_free ctx_free;
	fn_ctx_def_paths ctx_paths;
	fn_ctx_verify ctx_verify;
	fn_ssl_new ssl_new;
	fn_ssl_free ssl_free;
	fn_ssl_set_fd ssl_set_fd;
	fn_ssl_ctrl ssl_ctrl;
	fn_ssl_connect ssl_connect;
	fn_ssl_read ssl_read;
	fn_ssl_write ssl_write;
	fn_ssl_shutdown ssl_shutdown;
} tls;

static SDL_Mutex *tls_lock;
static int load_tls(void) {
#ifdef _WIN32
	return 0;
#else
	if (!tls_lock) tls_lock = SDL_CreateMutex();
	SDL_LockMutex(tls_lock);
	if (tls.tried) { int r = tls.ok; SDL_UnlockMutex(tls_lock); return r; }
	tls.tried = 1;
	static const char *names[] = { "libssl.so.3", "libssl.so", "libssl.so.1.1" };
	void *h = 0;
	for (int i = 0; i < 3 && !h; i++) h = dlopen(names[i], RTLD_LAZY | RTLD_LOCAL);
	if (h) {
		tls.tls_client = (fn_tls_method)dlsym(h, "TLS_client_method");
		tls.ctx_new = (fn_ctx_new)dlsym(h, "SSL_CTX_new");
		tls.ctx_free = (fn_ctx_free)dlsym(h, "SSL_CTX_free");
		tls.ctx_paths = (fn_ctx_def_paths)dlsym(h, "SSL_CTX_set_default_verify_paths");
		tls.ctx_verify = (fn_ctx_verify)dlsym(h, "SSL_CTX_set_verify");
		tls.ssl_new = (fn_ssl_new)dlsym(h, "SSL_new");
		tls.ssl_free = (fn_ssl_free)dlsym(h, "SSL_free");
		tls.ssl_set_fd = (fn_ssl_set_fd)dlsym(h, "SSL_set_fd");
		tls.ssl_ctrl = (fn_ssl_ctrl)dlsym(h, "SSL_ctrl");
		tls.ssl_connect = (fn_ssl_connect)dlsym(h, "SSL_connect");
		tls.ssl_read = (fn_ssl_read)dlsym(h, "SSL_read");
		tls.ssl_write = (fn_ssl_write)dlsym(h, "SSL_write");
		tls.ssl_shutdown = (fn_ssl_shutdown)dlsym(h, "SSL_shutdown");
		tls.ok = tls.tls_client && tls.ctx_new && tls.ctx_free && tls.ssl_new && tls.ssl_free
			&& tls.ssl_set_fd && tls.ssl_connect && tls.ssl_read && tls.ssl_write;
	}
	int r = tls.ok;
	SDL_UnlockMutex(tls_lock);
	return r;
#endif
}

typedef struct {
	SDL_Mutex *mu;
	int done, cancelled;
	char *method, *url, *hdrs;
	unsigned char *req_body;
	size_t req_len;
	int status;
	unsigned char *resp_body;
	size_t resp_len;
	char err[256];
} HttpJob;

static void job_free(HttpJob *j) {
	if (!j) return;
	if (j->mu) SDL_DestroyMutex(j->mu);
	free(j->method);
	free(j->url);
	free(j->hdrs);
	free(j->req_body);
	free(j->resp_body);
	free(j);
}

static int parse_url(const char *url, int *is_tls, char *host, size_t hcap, char *port, size_t pcap, char *path, size_t pathcap) {
	const char *p = url;
	if (strncmp(p, "https://", 8) == 0) { *is_tls = 1; p += 8; snprintf(port, pcap, "443"); }
	else if (strncmp(p, "http://", 7) == 0) { *is_tls = 0; p += 7; snprintf(port, pcap, "80"); }
	else return 0;
	const char *slash = strchr(p, '/');
	const char *q = strchr(p, '?');
	const char *end = slash ? slash : (q ? q : p + strlen(p));
	if (end == p) return 0;
	if (*p == '[') {
		const char *rb = memchr(p, ']', (size_t)(end - p));
		if (!rb) return 0;
		size_t hl = (size_t)(rb - (p + 1));
		if (!hl || hl >= hcap) return 0;
		memcpy(host, p + 1, hl); host[hl] = 0;
		if (rb + 1 < end && rb[1] == ':') {
			size_t pl = (size_t)(end - (rb + 2));
			if (!pl || pl >= pcap) return 0;
			memcpy(port, rb + 2, pl); port[pl] = 0;
		}
	} else {
		const char *col = memchr(p, ':', (size_t)(end - p));
		size_t hl = col ? (size_t)(col - p) : (size_t)(end - p);
		if (!hl || hl >= hcap) return 0;
		memcpy(host, p, hl); host[hl] = 0;
		if (col) {
			size_t pl = (size_t)(end - (col + 1));
			if (!pl || pl >= pcap) return 0;
			memcpy(port, col + 1, pl); port[pl] = 0;
		}
	}
	if (!*end) snprintf(path, pathcap, "/");
	else if (*end == '?') snprintf(path, pathcap, "/%s", end);
	else snprintf(path, pathcap, "%s", end);
	return 1;
}

static int ci_contains(const char *hay, size_t n, const char *needle) {
	size_t m = strlen(needle);
	if (m == 0 || m > n) return 0;
	for (size_t i = 0; i + m <= n; i++) {
		size_t k = 0;
		while (k < m && tolower((unsigned char)hay[i + k]) == tolower((unsigned char)needle[k])) k++;
		if (k == m) return 1;
	}
	return 0;
}

static unsigned char *decode_chunked(const unsigned char *in, size_t n, size_t *out_n) {
	unsigned char *out = malloc(n + 1);
	if (!out) return 0;
	size_t pos = 0, w = 0;
	while (pos < n) {
		size_t line_end = pos;
		while (line_end + 1 < n && !(in[line_end] == '\r' && in[line_end + 1] == '\n')) line_end++;
		if (line_end + 1 >= n) break;
		char hex[32];
		size_t hl = line_end - pos;
		if (hl >= sizeof hex) hl = sizeof hex - 1;
		memcpy(hex, in + pos, hl); hex[hl] = 0;
		char *semi = strchr(hex, ';');
		if (semi) *semi = 0;
		unsigned long chunk = strtoul(hex, 0, 16);
		pos = line_end + 2;
		if (chunk == 0) break;
		if (pos + chunk > n) chunk = n - pos;
		memcpy(out + w, in + pos, chunk);
		w += chunk;
		pos += chunk;
		if (pos + 1 < n && in[pos] == '\r' && in[pos + 1] == '\n') pos += 2;
	}
	*out_n = w;
	return out;
}

static int SDLCALL http_worker(void *arg) {
	HttpJob *j = (HttpJob *)arg;
	int is_tls = 0;
	char host[256], port[16], path[2048];
	if (!parse_url(j->url, &is_tls, host, sizeof host, port, sizeof port, path, sizeof path)) {
		snprintf(j->err, sizeof j->err, "invalid URL");
		goto finish;
	}
#ifdef _WIN32
	{ WSADATA w; WSAStartup(MAKEWORD(2, 2), &w); }
#endif
	if (is_tls && !load_tls()) {
		snprintf(j->err, sizeof j->err, "HTTPS unavailable (libssl not found)");
		goto finish;
	}
	struct addrinfo hints = { .ai_family = AF_UNSPEC, .ai_socktype = SOCK_STREAM };
	struct addrinfo *res = 0;
	if (getaddrinfo(host, port, &hints, &res) != 0 || !res) {
		snprintf(j->err, sizeof j->err, "DNS resolution failed");
		goto finish;
	}
	http_sock_t fd = HTTP_BAD_SOCK;
	for (struct addrinfo *a = res; a; a = a->ai_next) {
		fd = socket(a->ai_family, a->ai_socktype, a->ai_protocol);
		if (fd == HTTP_BAD_SOCK) continue;
#ifdef _WIN32
		DWORD tv = 15000;
		setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, (const char *)&tv, sizeof tv);
		setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, (const char *)&tv, sizeof tv);
#else
		struct timeval tv = { 15, 0 };
		setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
		setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof tv);
#endif
		if (connect(fd, a->ai_addr, (socklen_t)a->ai_addrlen) == 0) break;
		http_close(fd);
		fd = HTTP_BAD_SOCK;
	}
	freeaddrinfo(res);
	if (fd == HTTP_BAD_SOCK) {
		snprintf(j->err, sizeof j->err, "connection failed");
		goto finish;
	}

	void *ctx = 0, *ssl = 0;
	if (is_tls) {
		ctx = tls.ctx_new(tls.tls_client());
		if (!ctx) { http_close(fd); snprintf(j->err, sizeof j->err, "TLS context error"); goto finish; }
		if (tls.ctx_paths) tls.ctx_paths(ctx);
		if (tls.ctx_verify) tls.ctx_verify(ctx, 1 /* SSL_VERIFY_PEER */, 0);
		ssl = tls.ssl_new(ctx);
		if (!ssl) { tls.ctx_free(ctx); http_close(fd); snprintf(j->err, sizeof j->err, "TLS alloc error"); goto finish; }
		if (tls.ssl_ctrl) tls.ssl_ctrl(ssl, 55 /* SSL_CTRL_SET_TLSEXT_HOSTNAME */, 0 /* TLSEXT_NAMETYPE_host_name */, host);
		tls.ssl_set_fd(ssl, (int)fd);
		if (tls.ssl_connect(ssl) <= 0) {
			tls.ssl_free(ssl); tls.ctx_free(ctx); http_close(fd);
			snprintf(j->err, sizeof j->err, "TLS handshake failed");
			goto finish;
		}
	}

	/* Format HTTP/1.1 request */
	size_t hcap = 512 + strlen(j->method) + strlen(path) + strlen(host) + strlen(j->hdrs);
	char *req = malloc(hcap);
	if (!req) {
		if (ssl) { tls.ssl_free(ssl); tls.ctx_free(ctx); }
		http_close(fd);
		snprintf(j->err, sizeof j->err, "out of memory");
		goto finish;
	}
	int rn = snprintf(req, hcap,
		"%s %s HTTP/1.1\r\nHost: %s\r\nUser-Agent: b2d/0.14\r\nConnection: close\r\n%s%s",
		j->method, path, host, j->hdrs, j->req_len > 0 ? "" : "\r\n");
	if (j->req_len > 0) {
		rn += snprintf(req + rn, hcap - (size_t)rn, "Content-Length: %zu\r\n\r\n", j->req_len);
	}
	/* Send request headers + body */
	size_t sent = 0;
	int send_ok = 1;
	while (sent < (size_t)rn) {
		int n = ssl ? tls.ssl_write(ssl, req + sent, (int)((size_t)rn - sent))
			: (int)send(fd, req + sent, (int)((size_t)rn - sent), 0);
		if (n <= 0) { send_ok = 0; break; }
		sent += (size_t)n;
	}
	free(req);
	sent = 0;
	while (send_ok && sent < j->req_len) {
		int n = ssl ? tls.ssl_write(ssl, j->req_body + sent, (int)(j->req_len - sent))
			: (int)send(fd, (const char *)(j->req_body + sent), (int)(j->req_len - sent), 0);
		if (n <= 0) { send_ok = 0; break; }
		sent += (size_t)n;
	}
	if (!send_ok) {
		if (ssl) { tls.ssl_free(ssl); tls.ctx_free(ctx); }
		http_close(fd);
		snprintf(j->err, sizeof j->err, "send failed");
		goto finish;
	}

	/* Read full HTTP response (capped at 16 MB for safety). */
	size_t cap = 16384, len = 0;
	unsigned char *raw = malloc(cap);
	if (!raw) {
		if (ssl) { tls.ssl_free(ssl); tls.ctx_free(ctx); }
		http_close(fd);
		snprintf(j->err, sizeof j->err, "out of memory");
		goto finish;
	}
	const size_t MAX_RESP = 16u * 1024u * 1024u;
	while (len < MAX_RESP) {
		if (cap - len < 8192) {
			size_t ncap = cap * 2;
			if (ncap > MAX_RESP) ncap = MAX_RESP;
			unsigned char *nb = realloc(raw, ncap);
			if (!nb) break;
			raw = nb; cap = ncap;
		}
		int n = ssl ? tls.ssl_read(ssl, raw + len, (int)(cap - len))
			: (int)recv(fd, (char *)(raw + len), (int)(cap - len), 0);
		if (n <= 0) break;
		len += (size_t)n;
	}
	if (ssl) {
		if (tls.ssl_shutdown) tls.ssl_shutdown(ssl);
		tls.ssl_free(ssl);
		tls.ctx_free(ctx);
	}
	http_close(fd);

	/* Parse HTTP status & headers */
	size_t sep = 0;
	for (size_t i = 0; i + 3 < len; i++) {
		if (raw[i] == '\r' && raw[i + 1] == '\n' && raw[i + 2] == '\r' && raw[i + 3] == '\n') { sep = i; break; }
	}
	if (sep < 12 || strncmp((const char *)raw, "HTTP/", 5) != 0) {
		free(raw);
		snprintf(j->err, sizeof j->err, "malformed HTTP response");
		goto finish;
	}
	const char *sp = memchr(raw, ' ', sep);
	j->status = sp ? atoi(sp + 1) : 0;
	size_t body_off = sep + 4;
	size_t body_len = len > body_off ? len - body_off : 0;
	if (ci_contains((const char *)raw, sep, "transfer-encoding: chunked")) {
		j->resp_body = decode_chunked(raw + body_off, body_len, &j->resp_len);
	} else {
		j->resp_body = malloc(body_len + 1);
		if (j->resp_body && body_len) memcpy(j->resp_body, raw + body_off, body_len);
		j->resp_len = j->resp_body ? body_len : 0;
	}
	free(raw);

finish:;
	SDL_LockMutex(j->mu);
	j->done = 1;
	int del = j->cancelled;
	SDL_UnlockMutex(j->mu);
	if (del) job_free(j);
	return 0;
}

uint64_t b2d_http_start(const char *method, size_t mlen, const char *url, size_t ulen, const char *hdrs, size_t hlen, const unsigned char *body, size_t blen) {
	HttpJob *j = calloc(1, sizeof *j);
	if (!j) return 0;
	j->mu = SDL_CreateMutex();
	j->method = malloc(mlen + 1);
	j->url = malloc(ulen + 1);
	j->hdrs = malloc(hlen + 1);
	if (!j->mu || !j->method || !j->url || !j->hdrs) { job_free(j); return 0; }
	memcpy(j->method, method, mlen); j->method[mlen] = 0;
	memcpy(j->url, url, ulen); j->url[ulen] = 0;
	if (hlen) memcpy(j->hdrs, hdrs, hlen); j->hdrs[hlen] = 0;
	if (blen && body) {
		j->req_body = malloc(blen);
		if (!j->req_body) { job_free(j); return 0; }
		memcpy(j->req_body, body, blen);
		j->req_len = blen;
	}
	SDL_Thread *t = SDL_CreateThread(http_worker, "b2d-http", j);
	if (!t) { job_free(j); return 0; }
	SDL_DetachThread(t);
	return (uint64_t)(uintptr_t)j;
}

int b2d_http_poll(uint64_t id, int *status, uint64_t *body_len, uint64_t *err_len) {
	HttpJob *j = (HttpJob *)(uintptr_t)id;
	if (!j) return 1;
	SDL_LockMutex(j->mu);
	int done = j->done;
	if (done) {
		*status = j->status;
		*body_len = (uint64_t)j->resp_len;
		*err_len = (uint64_t)strlen(j->err);
	}
	SDL_UnlockMutex(j->mu);
	return done;
}

void b2d_http_take(uint64_t id, unsigned char *body, size_t bcap, char *err, size_t ecap) {
	HttpJob *j = (HttpJob *)(uintptr_t)id;
	if (!j) return;
	if (body && bcap > 0 && j->resp_body && j->resp_len > 0) {
		size_t n = j->resp_len < bcap ? j->resp_len : bcap;
		memcpy(body, j->resp_body, n);
	}
	if (err && ecap > 0) {
		size_t el = strlen(j->err);
		if (el > ecap) el = ecap;
		if (el) memcpy(err, j->err, el);
	}
	job_free(j);
}

void b2d_http_cancel(uint64_t id) {
	HttpJob *j = (HttpJob *)(uintptr_t)id;
	if (!j) return;
	SDL_LockMutex(j->mu);
	j->cancelled = 1;
	int done = j->done;
	SDL_UnlockMutex(j->mu);
	if (done) job_free(j);
}
