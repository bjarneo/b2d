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
#include <windows.h>
typedef SOCKET http_sock_t;
#define HTTP_BAD_SOCK INVALID_SOCKET
#define http_close(s) closesocket(s)

/* Dynamic WinHTTP loader so HTTPS works on Windows 10 and 11 without OpenSSL. */
typedef void *HINTERNET;
typedef uint16_t INTERNET_PORT;
#define B2D_WINHTTP_ACCESS_TYPE_DEFAULT_PROXY 0
#define B2D_WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY 4
#define B2D_WINHTTP_FLAG_SECURE 0x00800000
#define B2D_WINHTTP_ADDREQ_FLAG_ADD 0x20000000
#define B2D_WINHTTP_QUERY_STATUS_CODE 19
#define B2D_WINHTTP_QUERY_FLAG_NUMBER 0x20000000
typedef HINTERNET (WINAPI *fn_wh_open)(const wchar_t *, DWORD, const wchar_t *, const wchar_t *, DWORD);
typedef BOOL (WINAPI *fn_wh_timeouts)(HINTERNET, int, int, int, int);
typedef HINTERNET (WINAPI *fn_wh_connect)(HINTERNET, const wchar_t *, INTERNET_PORT, DWORD);
typedef HINTERNET (WINAPI *fn_wh_open_req)(HINTERNET, const wchar_t *, const wchar_t *, const wchar_t *, const wchar_t *, const wchar_t **, DWORD);
typedef BOOL (WINAPI *fn_wh_add_hdr)(HINTERNET, const wchar_t *, DWORD, DWORD);
typedef BOOL (WINAPI *fn_wh_send)(HINTERNET, const wchar_t *, DWORD, void *, DWORD, DWORD, uintptr_t);
typedef BOOL (WINAPI *fn_wh_recv_resp)(HINTERNET, void *);
typedef BOOL (WINAPI *fn_wh_query_hdr)(HINTERNET, DWORD, const wchar_t *, void *, DWORD *, DWORD *);
typedef BOOL (WINAPI *fn_wh_query_avail)(HINTERNET, DWORD *);
typedef BOOL (WINAPI *fn_wh_read)(HINTERNET, void *, DWORD, DWORD *);
typedef BOOL (WINAPI *fn_wh_close)(HINTERNET);

static struct {
	int tried, ok;
	fn_wh_open open;
	fn_wh_timeouts timeouts;
	fn_wh_connect connect;
	fn_wh_open_req open_req;
	fn_wh_add_hdr add_hdr;
	fn_wh_send send;
	fn_wh_recv_resp recv_resp;
	fn_wh_query_hdr query_hdr;
	fn_wh_query_avail query_avail;
	fn_wh_read read;
	fn_wh_close close;
} wh;

static wchar_t *utf8_to_wide(const char *s) {
	if (!s) return 0;
	int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, 0, 0);
	if (n <= 0) return 0;
	wchar_t *w = malloc((size_t)n * sizeof(wchar_t));
	if (!w) return 0;
	if (MultiByteToWideChar(CP_UTF8, 0, s, -1, w, n) <= 0) { free(w); return 0; }
	return w;
}
#else
#include <arpa/inet.h>
#include <dlfcn.h>
#include <errno.h>
#include <netdb.h>
#include <signal.h>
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
typedef int (*fn_ssl_set1_host)(void *, const char *);
typedef void *(*fn_ssl_get0_param)(void *);
typedef int (*fn_x509_set1_ip_asc)(void *, const char *);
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
	fn_ssl_set1_host ssl_set1_host;
	fn_ssl_get0_param ssl_get0_param;
	fn_x509_set1_ip_asc x509_set1_ip_asc;
	fn_ssl_connect ssl_connect;
	fn_ssl_read ssl_read;
	fn_ssl_write ssl_write;
	fn_ssl_shutdown ssl_shutdown;
} tls;

static SDL_InitState tls_init_state;
static int load_tls(void) {
#ifdef _WIN32
	if (SDL_ShouldInit(&tls_init_state)) {
		wh.tried = 1;
		HMODULE h = LoadLibraryA("winhttp.dll");
		if (h) {
			wh.open = (fn_wh_open)GetProcAddress(h, "WinHttpOpen");
			wh.timeouts = (fn_wh_timeouts)GetProcAddress(h, "WinHttpSetTimeouts");
			wh.connect = (fn_wh_connect)GetProcAddress(h, "WinHttpConnect");
			wh.open_req = (fn_wh_open_req)GetProcAddress(h, "WinHttpOpenRequest");
			wh.add_hdr = (fn_wh_add_hdr)GetProcAddress(h, "WinHttpAddRequestHeaders");
			wh.send = (fn_wh_send)GetProcAddress(h, "WinHttpSendRequest");
			wh.recv_resp = (fn_wh_recv_resp)GetProcAddress(h, "WinHttpReceiveResponse");
			wh.query_hdr = (fn_wh_query_hdr)GetProcAddress(h, "WinHttpQueryHeaders");
			wh.query_avail = (fn_wh_query_avail)GetProcAddress(h, "WinHttpQueryDataAvailable");
			wh.read = (fn_wh_read)GetProcAddress(h, "WinHttpReadData");
			wh.close = (fn_wh_close)GetProcAddress(h, "WinHttpCloseHandle");
			wh.ok = wh.open && wh.connect && wh.open_req && wh.send && wh.recv_resp
				&& wh.query_hdr && wh.query_avail && wh.read && wh.close;
		}
		SDL_SetInitialized(&tls_init_state, true);
	}
	return wh.ok;
#else
	if (SDL_ShouldInit(&tls_init_state)) {
		signal(SIGPIPE, SIG_IGN);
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
			tls.ssl_set1_host = (fn_ssl_set1_host)dlsym(h, "SSL_set1_host");
			tls.ssl_get0_param = (fn_ssl_get0_param)dlsym(h, "SSL_get0_param");
			tls.x509_set1_ip_asc = (fn_x509_set1_ip_asc)dlsym(h, "X509_VERIFY_PARAM_set1_ip_asc");
			tls.ssl_connect = (fn_ssl_connect)dlsym(h, "SSL_connect");
			tls.ssl_read = (fn_ssl_read)dlsym(h, "SSL_read");
			tls.ssl_write = (fn_ssl_write)dlsym(h, "SSL_write");
			tls.ssl_shutdown = (fn_ssl_shutdown)dlsym(h, "SSL_shutdown");
			tls.ok = tls.tls_client && tls.ctx_new && tls.ctx_free && tls.ctx_paths && tls.ctx_verify
				&& tls.ssl_new && tls.ssl_free && tls.ssl_set_fd && tls.ssl_set1_host
				&& tls.ssl_connect && tls.ssl_read && tls.ssl_write;
		}
		SDL_SetInitialized(&tls_init_state, true);
	}
	return tls.ok;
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
	const char *end = p;
	while (*end && *end != '/' && *end != '?' && *end != '#') end++;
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
	const char *frag = strchr(end, '#');
	size_t rest_len = frag ? (size_t)(frag - end) : strlen(end);
	if (rest_len == 0) {
		if (pathcap < 2) return 0;
		path[0] = '/'; path[1] = 0;
	} else if (*end == '?') {
		if (rest_len + 2 > pathcap) return 0;
		path[0] = '/';
		memcpy(path + 1, end, rest_len);
		path[rest_len + 1] = 0;
	} else {
		if (rest_len + 1 > pathcap) return 0;
		memcpy(path, end, rest_len);
		path[rest_len] = 0;
	}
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
		char *endptr = 0;
		errno = 0;
		unsigned long chunk_ul = strtoul(hex, &endptr, 16);
		if (endptr == hex || errno == ERANGE) break;
		size_t chunk = (size_t)chunk_ul;
		pos = line_end + 2;
		if (chunk == 0) break;
		if (chunk > n - pos) chunk = n - pos;
		memcpy(out + w, in + pos, chunk);
		w += chunk;
		pos += chunk;
		if (pos + 1 < n && in[pos] == '\r' && in[pos + 1] == '\n') pos += 2;
	}
	*out_n = w;
	return out;
}

#ifdef _WIN32
static void http_winhttp_run(HttpJob *j, const char *host, const char *port, const char *path) {
	const size_t MAX_RESP = 16u * 1024u * 1024u;
	if (!load_tls()) {
		snprintf(j->err, sizeof j->err, "HTTPS unavailable (winhttp.dll not found)");
		return;
	}
	wchar_t *whost = utf8_to_wide(host);
	wchar_t *wmethod = utf8_to_wide(j->method);
	wchar_t *wpath = utf8_to_wide(path);
	wchar_t *whdrs = j->hdrs && j->hdrs[0] ? utf8_to_wide(j->hdrs) : 0;
	if (!whost || !wmethod || !wpath) {
		free(whost); free(wmethod); free(wpath); free(whdrs);
		snprintf(j->err, sizeof j->err, "out of memory");
		return;
	}
	HINTERNET sess = wh.open(L"b2d/0.18", B2D_WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, 0, 0, 0);
	if (!sess) sess = wh.open(L"b2d/0.18", B2D_WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, 0, 0, 0);
	if (!sess) {
		free(whost); free(wmethod); free(wpath); free(whdrs);
		snprintf(j->err, sizeof j->err, "WinHTTP session failed");
		return;
	}
	if (wh.timeouts) wh.timeouts(sess, 15000, 15000, 15000, 15000);
	INTERNET_PORT pnum = (INTERNET_PORT)atoi(port);
	if (!pnum) pnum = 443;
	HINTERNET conn = wh.connect(sess, whost, pnum, 0);
	HINTERNET req = conn ? wh.open_req(conn, wmethod, wpath, 0, 0, 0, B2D_WINHTTP_FLAG_SECURE) : 0;
	if (!req) {
		if (conn) wh.close(conn);
		wh.close(sess);
		free(whost); free(wmethod); free(wpath); free(whdrs);
		snprintf(j->err, sizeof j->err, "connection failed");
		return;
	}
	if (whdrs && wh.add_hdr) wh.add_hdr(req, whdrs, (DWORD)-1, B2D_WINHTTP_ADDREQ_FLAG_ADD);
	BOOL ok = wh.send(req, 0, 0, j->req_body, (DWORD)j->req_len, (DWORD)j->req_len, 0);
	if (ok) ok = wh.recv_resp(req, 0);
	if (!ok) {
		snprintf(j->err, sizeof j->err, "TLS request failed");
	} else {
		DWORD status = 0, slen = sizeof status;
		if (wh.query_hdr(req, B2D_WINHTTP_QUERY_STATUS_CODE | B2D_WINHTTP_QUERY_FLAG_NUMBER, 0, &status, &slen, 0)) {
			j->status = (int)status;
		}
		size_t cap = 16384, len = 0;
		unsigned char *buf = malloc(cap);
		if (!buf) {
			snprintf(j->err, sizeof j->err, "out of memory");
		} else {
			while (len < MAX_RESP) {
				DWORD avail = 0;
				if (!wh.query_avail(req, &avail) || avail == 0) break;
				if (len + avail > MAX_RESP) avail = (DWORD)(MAX_RESP - len);
				if (len + avail > cap) {
					size_t ncap = cap * 2;
					while (ncap < len + avail) ncap *= 2;
					if (ncap > MAX_RESP) ncap = MAX_RESP;
					unsigned char *nb = realloc(buf, ncap);
					if (!nb) break;
					buf = nb; cap = ncap;
				}
				DWORD got = 0;
				if (!wh.read(req, buf + len, avail, &got) || got == 0) break;
				len += got;
			}
			j->resp_body = buf;
			j->resp_len = len;
		}
	}
	wh.close(req);
	wh.close(conn);
	wh.close(sess);
	free(whost); free(wmethod); free(wpath); free(whdrs);
}
#endif

static int SDLCALL http_worker(void *arg) {
	HttpJob *j = (HttpJob *)arg;
	int is_tls = 0;
	char host[256], port[16], path[2048];
	if (!parse_url(j->url, &is_tls, host, sizeof host, port, sizeof port, path, sizeof path)) {
		snprintf(j->err, sizeof j->err, "invalid URL");
		goto finish;
	}
#ifdef _WIN32
	if (is_tls) {
		http_winhttp_run(j, host, port, path);
		goto finish;
	}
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
		/* Verify peer certificate against hostname or IP literal (RFC 6125). */
		int host_ok = 0;
#ifndef _WIN32
		unsigned char ip_tmp[16];
		int is_ip = (inet_pton(AF_INET, host, ip_tmp) == 1 || inet_pton(AF_INET6, host, ip_tmp) == 1);
		if (is_ip && tls.ssl_get0_param && tls.x509_set1_ip_asc) {
			void *param = tls.ssl_get0_param(ssl);
			host_ok = param && tls.x509_set1_ip_asc(param, host) == 1;
		} else {
			if (tls.ssl_ctrl) tls.ssl_ctrl(ssl, 55 /* SSL_CTRL_SET_TLSEXT_HOSTNAME */, 0 /* TLSEXT_NAMETYPE_host_name */, host);
			host_ok = tls.ssl_set1_host && tls.ssl_set1_host(ssl, host) == 1;
		}
#endif
		if (!host_ok) {
			tls.ssl_free(ssl); tls.ctx_free(ctx); http_close(fd);
			snprintf(j->err, sizeof j->err, "TLS hostname setup failed");
			goto finish;
		}
		tls.ssl_set_fd(ssl, (int)fd);
		if (tls.ssl_connect(ssl) <= 0) {
			tls.ssl_free(ssl); tls.ctx_free(ctx); http_close(fd);
			snprintf(j->err, sizeof j->err, "TLS handshake failed");
			goto finish;
		}
	}

	/* Format HTTP/1.1 request including non-default port in Host header. */
	int default_port = (is_tls && strcmp(port, "443") == 0) || (!is_tls && strcmp(port, "80") == 0);
	int ipv6_host = strchr(host, ':') != 0;
	char host_hdr[300];
	if (default_port) {
		snprintf(host_hdr, sizeof host_hdr, ipv6_host ? "[%s]" : "%s", host);
	} else {
		snprintf(host_hdr, sizeof host_hdr, ipv6_host ? "[%s]:%s" : "%s:%s", host, port);
	}
	size_t hcap = 512 + strlen(j->method) + strlen(path) + strlen(host_hdr) + strlen(j->hdrs);
	char *req = malloc(hcap);
	if (!req) {
		if (ssl) { tls.ssl_free(ssl); tls.ctx_free(ctx); }
		http_close(fd);
		snprintf(j->err, sizeof j->err, "out of memory");
		goto finish;
	}
	int rn = snprintf(req, hcap,
		"%s %s HTTP/1.1\r\nHost: %s\r\nUser-Agent: b2d/1.0\r\nConnection: close\r\n%s%s",
		j->method, path, host_hdr, j->hdrs, j->req_len > 0 ? "" : "\r\n");
	if (j->req_len > 0) {
		rn += snprintf(req + rn, hcap - (size_t)rn, "Content-Length: %zu\r\n\r\n", j->req_len);
	}
	/* Send request headers + body with MSG_NOSIGNAL on POSIX to prevent SIGPIPE termination. */
#ifdef MSG_NOSIGNAL
	const int send_flags = MSG_NOSIGNAL;
#else
	const int send_flags = 0;
#endif
	size_t sent = 0;
	int send_ok = 1;
	while (sent < (size_t)rn) {
		int n = ssl ? tls.ssl_write(ssl, req + sent, (int)((size_t)rn - sent))
			: (int)send(fd, req + sent, (int)((size_t)rn - sent), send_flags);
		if (n <= 0) { send_ok = 0; break; }
		sent += (size_t)n;
	}
	free(req);
	sent = 0;
	while (send_ok && sent < j->req_len) {
		int n = ssl ? tls.ssl_write(ssl, j->req_body + sent, (int)(j->req_len - sent))
			: (int)send(fd, (const char *)(j->req_body + sent), (int)(j->req_len - sent), send_flags);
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
