/* Minimal weak fallback C/math/SDL helpers for b2d WebAssembly builds.
   Blood's wasm32 runtime already provides malloc/free/memcpy/snprintf/math;
   every fallback here is weak so Blood's symbols win whenever present. */
#include <math.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define WEAK __attribute__((weak))

extern double js_sin(double x);
extern double js_cos(double x);
extern double js_tan(double x);
extern double js_asin(double x);
extern double js_acos(double x);
extern double js_atan(double x);
extern double js_atan2(double y, double x);
extern double js_pow(double a, double b);
extern double js_exp(double x);
extern double js_log(double x);
extern double js_fmod(double a, double b);
extern void js_log_str(const char *s, size_t n);
extern double js_now_ms(void);

static FILE std_out_s, std_err_s;
WEAK FILE *stdout = &std_out_s;
WEAK FILE *stderr = &std_err_s;

WEAK void *aligned_alloc(size_t align, size_t size) { (void)align; return malloc(size ? size : 1); }
WEAK void abort(void) { __builtin_trap(); }
WEAK void exit(int code) { (void)code; __builtin_trap(); }

WEAK size_t strnlen(const char *s, size_t max) { size_t n = 0; while (n < max && s[n]) n++; return n; }
WEAK int strncmp(const char *a, const char *b, size_t n) {
	for (size_t i = 0; i < n; i++) if (a[i] != b[i] || !a[i]) return (int)(unsigned char)a[i] - (int)(unsigned char)b[i];
	return 0;
}
WEAK char *strcpy(char *dst, const char *src) { char *r = dst; while ((*dst++ = *src++)); return r; }
WEAK char *strncpy(char *dst, const char *src, size_t n) {
	size_t i = 0;
	for (; i < n && src[i]; i++) dst[i] = src[i];
	for (; i < n; i++) dst[i] = 0;
	return dst;
}
WEAK char *strchr(const char *s, int c) { for (;; s++) { if (*s == (char)c) return (char *)s; if (!*s) return 0; } }
WEAK char *strrchr(const char *s, int c) { const char *l = 0; for (;; s++) { if (*s == (char)c) l = s; if (!*s) return (char *)l; } }
WEAK char *strstr(const char *h, const char *n) {
	size_t nl = strlen(n);
	if (!nl) return (char *)h;
	for (; *h; h++) if (*h == *n && strncmp(h, n, nl) == 0) return (char *)h;
	return 0;
}
WEAK char *strdup(const char *s) { size_t n = strlen(s) + 1; char *p = malloc(n); if (p) memcpy(p, s, n); return p; }

WEAK int abs(int x) { return x < 0 ? -x : x; }
WEAK long labs(long x) { return x < 0 ? -x : x; }
WEAK long long llabs(long long x) { return x < 0 ? -x : x; }
WEAK long strtol(const char *s, char **end, int base) {
	while (*s == ' ' || *s == '\t' || *s == '\n') s++;
	int neg = 0; if (*s == '-') { neg = 1; s++; } else if (*s == '+') s++;
	if (base == 0) { if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) { base = 16; s += 2; } else if (s[0] == '0') base = 8; else base = 10; }
	unsigned long v = 0;
	while (*s) {
		int d = (*s >= '0' && *s <= '9') ? *s - '0' : (*s >= 'a' && *s <= 'f') ? *s - 'a' + 10 : (*s >= 'A' && *s <= 'F') ? *s - 'A' + 10 : 99;
		if (d >= base) break;
		v = v * (unsigned long)base + (unsigned long)d; s++;
	}
	if (end) *end = (char *)s;
	return neg ? -(long)v : (long)v;
}
WEAK unsigned long strtoul(const char *s, char **end, int base) { return (unsigned long)strtol(s, end, base); }
WEAK int atoi(const char *s) { return (int)strtol(s, 0, 10); }
WEAK float strtof(const char *s, char **end) { return (float)strtod(s, end); }

static void swap_b(unsigned char *a, unsigned char *b, size_t n) {
	for (size_t i = 0; i < n; i++) { unsigned char t = a[i]; a[i] = b[i]; b[i] = t; }
}
static void qs_sift(unsigned char *a, size_t root, size_t end, size_t sz, int (*cmp)(const void *, const void *)) {
	while (root * 2 + 1 < end) {
		size_t c = root * 2 + 1;
		if (c + 1 < end && cmp(a + c * sz, a + (c + 1) * sz) < 0) c++;
		if (cmp(a + root * sz, a + c * sz) >= 0) return;
		swap_b(a + root * sz, a + c * sz, sz);
		root = c;
	}
}
WEAK void qsort(void *base, size_t n, size_t size, int (*cmp)(const void *, const void *)) {
	if (n < 2 || !size) return;
	unsigned char *a = base;
	for (size_t i = n / 2; i > 0; i--) qs_sift(a, i - 1, n, size, cmp);
	for (size_t end = n; end > 1; end--) { swap_b(a, a + (end - 1) * size, size); qs_sift(a, 0, end - 1, size, cmp); }
}

static void wp_ch(char *buf, size_t cap, size_t *pos, char c) { if (*pos + 1 < cap) buf[*pos] = c; (*pos)++; }
static void wp_str(char *buf, size_t cap, size_t *pos, const char *s, int max_n) {
	if (!s) s = "(null)";
	for (int i = 0; s[i] && (max_n < 0 || i < max_n); i++) wp_ch(buf, cap, pos, s[i]);
}
static void wp_uint(char *buf, size_t cap, size_t *pos, unsigned long long v, unsigned base) {
	static const char HEX[] = "0123456789abcdef";
	char tmp[32]; int n = 0;
	if (!v) tmp[n++] = '0';
	while (v) { tmp[n++] = HEX[v % base]; v /= base; }
	while (n > 0) wp_ch(buf, cap, pos, tmp[--n]);
}
WEAK int vsnprintf(char *buf, size_t cap, const char *fmt, va_list ap) {
	size_t pos = 0;
	for (; *fmt; fmt++) {
		if (*fmt != '%') { wp_ch(buf, cap, &pos, *fmt); continue; }
		fmt++;
		int prec = -1, longs = 0;
		while (*fmt == '-' || *fmt == '+' || *fmt == ' ' || *fmt == '0') fmt++;
		while (*fmt >= '0' && *fmt <= '9') fmt++;
		if (*fmt == '.') { fmt++; if (*fmt == '*') { prec = va_arg(ap, int); fmt++; } else { prec = 0; while (*fmt >= '0' && *fmt <= '9') prec = prec * 10 + (*fmt++ - '0'); } }
		while (*fmt == 'l' || *fmt == 'z') { longs++; fmt++; }
		if (*fmt == '%') wp_ch(buf, cap, &pos, '%');
		else if (*fmt == 'c') wp_ch(buf, cap, &pos, (char)va_arg(ap, int));
		else if (*fmt == 's') wp_str(buf, cap, &pos, va_arg(ap, const char *), prec);
		else if (*fmt == 'd' || *fmt == 'i') {
			long long v = longs >= 2 ? va_arg(ap, long long) : longs == 1 ? va_arg(ap, long) : va_arg(ap, int);
			if (v < 0) { wp_ch(buf, cap, &pos, '-'); wp_uint(buf, cap, &pos, (unsigned long long)(-v), 10); }
			else wp_uint(buf, cap, &pos, (unsigned long long)v, 10);
		} else if (*fmt == 'u' || *fmt == 'x' || *fmt == 'X' || *fmt == 'p') {
			unsigned long long v = *fmt == 'p' ? (unsigned long long)(uintptr_t)va_arg(ap, void *) : longs >= 2 ? va_arg(ap, unsigned long long) : longs == 1 ? va_arg(ap, unsigned long) : va_arg(ap, unsigned);
			wp_uint(buf, cap, &pos, v, (*fmt == 'u') ? 10 : 16);
		} else if (*fmt == 'f' || *fmt == 'g') {
			double v = va_arg(ap, double);
			if (v < 0) { wp_ch(buf, cap, &pos, '-'); v = -v; }
			unsigned long long whole = (unsigned long long)v;
			unsigned long long frac = (unsigned long long)((v - (double)whole) * 1000.0 + 0.5);
			wp_uint(buf, cap, &pos, whole, 10); wp_ch(buf, cap, &pos, '.');
			if (frac < 100) wp_ch(buf, cap, &pos, '0');
			if (frac < 10) wp_ch(buf, cap, &pos, '0');
			wp_uint(buf, cap, &pos, frac % 1000, 10);
		}
	}
	if (cap > 0) buf[pos < cap ? pos : cap - 1] = 0;
	return (int)pos;
}

WEAK int fprintf(FILE *f, const char *fmt, ...) {
	(void)f; char tmp[512]; va_list ap; va_start(ap, fmt); int n = vsnprintf(tmp, sizeof tmp, fmt, ap); va_end(ap);
	js_log_str(tmp, (size_t)(n < 511 ? n : 511)); return n;
}
WEAK int puts(const char *s) { js_log_str(s, strlen(s)); return 0; }
WEAK int sscanf(const char *s, const char *fmt, ...) { (void)s; (void)fmt; return 0; }
WEAK int fscanf(FILE *f, const char *fmt, ...) { (void)f; (void)fmt; return 0; }
WEAK char *fgets(char *s, int n, FILE *f) { (void)s; (void)n; (void)f; return 0; }
WEAK int fputs(const char *s, FILE *f) { (void)s; (void)f; return 0; }
WEAK FILE *fopen(const char *path, const char *mode) { (void)path; (void)mode; return 0; }
WEAK int fclose(FILE *f) { (void)f; return 0; }
WEAK size_t fread(void *ptr, size_t size, size_t n, FILE *f) { (void)ptr; (void)size; (void)n; (void)f; return 0; }
WEAK size_t fwrite(const void *ptr, size_t size, size_t n, FILE *f) { (void)ptr; (void)size; (void)n; (void)f; return 0; }
WEAK int fseek(FILE *f, long off, int whence) { (void)f; (void)off; (void)whence; return -1; }
WEAK long ftell(FILE *f) { (void)f; return -1; }

void SDL_Log(const char *fmt, ...) {
	char tmp[512]; va_list ap; va_start(ap, fmt); int n = vsnprintf(tmp, sizeof tmp, fmt, ap); va_end(ap);
	js_log_str(tmp, (size_t)(n < 511 ? n : 511));
}
bool SDL_GL_ExtensionSupported(const char *ext) { (void)ext; return false; }
void *SDL_GL_GetProcAddress(const char *name) { (void)name; return 0; }

WEAK float sqrtf(float x) { return __builtin_sqrtf(x); }
WEAK double sqrt(double x) { return __builtin_sqrt(x); }
WEAK float fabsf(float x) { return __builtin_fabsf(x); }
WEAK double fabs(double x) { return __builtin_fabs(x); }
WEAK float floorf(float x) { return __builtin_floorf(x); }
WEAK double floor(double x) { return __builtin_floor(x); }
WEAK float ceilf(float x) { return __builtin_ceilf(x); }
WEAK double ceil(double x) { return __builtin_ceil(x); }
WEAK float truncf(float x) { return __builtin_truncf(x); }
WEAK double trunc(double x) { return __builtin_trunc(x); }
WEAK float roundf(float x) { return x >= 0.0f ? floorf(x + 0.5f) : ceilf(x - 0.5f); }
WEAK double round(double x) { return x >= 0.0 ? floor(x + 0.5) : ceil(x - 0.5); }
WEAK long lroundf(float x) { return (long)roundf(x); }
WEAK float copysignf(float x, float y) { return __builtin_copysignf(x, y); }
WEAK double copysign(double x, double y) { return __builtin_copysign(x, y); }
WEAK float fminf(float a, float b) { return isnan(a) ? b : isnan(b) ? a : a < b ? a : b; }
WEAK float fmaxf(float a, float b) { return isnan(a) ? b : isnan(b) ? a : a > b ? a : b; }
WEAK double fmin(double a, double b) { return isnan(a) ? b : isnan(b) ? a : a < b ? a : b; }
WEAK double fmax(double a, double b) { return isnan(a) ? b : isnan(b) ? a : a > b ? a : b; }
WEAK float sinf(float x) { return (float)js_sin(x); }
WEAK double sin(double x) { return js_sin(x); }
WEAK float cosf(float x) { return (float)js_cos(x); }
WEAK double cos(double x) { return js_cos(x); }
WEAK float tanf(float x) { return (float)js_tan(x); }
WEAK double tan(double x) { return js_tan(x); }
WEAK float asinf(float x) { return (float)js_asin(x); }
WEAK double asin(double x) { return js_asin(x); }
WEAK float acosf(float x) { return (float)js_acos(x); }
WEAK double acos(double x) { return js_acos(x); }
WEAK float atanf(float x) { return (float)js_atan(x); }
WEAK double atan(double x) { return js_atan(x); }
WEAK float atan2f(float y, float x) { return (float)js_atan2(y, x); }
WEAK double atan2(double y, double x) { return js_atan2(y, x); }
WEAK float powf(float a, float b) { return (float)js_pow(a, b); }
WEAK double pow(double a, double b) { return js_pow(a, b); }
WEAK float expf(float x) { return (float)js_exp(x); }
WEAK double exp(double x) { return js_exp(x); }
WEAK float exp2f(float x) { return (float)js_pow(2.0, x); }
WEAK float logf(float x) { return (float)js_log(x); }
WEAK double log(double x) { return js_log(x); }
WEAK float log2f(float x) { return (float)(js_log(x) * 1.4426950408889634); }
WEAK float hypotf(float a, float b) { return sqrtf(a * a + b * b); }
WEAK double hypot(double a, double b) { return sqrt(a * a + b * b); }
WEAK float ldexpf(float x, int e) { return (float)((double)x * js_pow(2.0, (double)e)); }
WEAK float frexpf(float x, int *e) {
	if (x == 0.0f) { *e = 0; return 0.0f; }
	int expv = (int)floorf(log2f(fabsf(x))) + 1;
	*e = expv;
	return x / (float)js_pow(2.0, (double)expv);
}
WEAK float cbrtf(float x) { return x < 0.0f ? -powf(-x, 1.0f / 3.0f) : powf(x, 1.0f / 3.0f); }
WEAK float sinhf(float x) { float e = expf(x); return (e - 1.0f / e) * 0.5f; }
WEAK float coshf(float x) { float e = expf(x); return (e + 1.0f / e) * 0.5f; }
WEAK float tanhf(float x) { float e = expf(2.0f * x); return (e - 1.0f) / (e + 1.0f); }
WEAK float remainderf(float a, float b) { return a - roundf(a / b) * b; }
WEAK double remainder(double a, double b) { return a - round(a / b) * b; }
WEAK float rintf(float x) { return __builtin_rintf(x); }
WEAK double rint(double x) { return __builtin_rint(x); }
