#pragma once
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <math.h>

#define SDLCALL
typedef uint8_t Uint8;
typedef int8_t Sint8;
typedef uint16_t Uint16;
typedef int16_t Sint16;
typedef uint32_t Uint32;
typedef int32_t Sint32;
typedef uint64_t Uint64;
typedef int64_t Sint64;

static inline void *SDL_malloc(size_t n) { return malloc(n); }
static inline void *SDL_calloc(size_t c, size_t n) { return calloc(c, n); }
static inline void *SDL_realloc(void *p, size_t n) { return realloc(p, n); }
static inline void SDL_free(void *p) { free(p); }
static inline void *SDL_aligned_alloc(size_t a, size_t n) { return aligned_alloc(a, n); }
static inline void SDL_aligned_free(void *p) { free(p); }
static inline const char *SDL_getenv(const char *k) { return getenv(k); }
static inline int SDL_atoi(const char *s) { return atoi(s); }
static inline float SDL_powf(float a, float b) { return powf(a, b); }
static inline long SDL_lroundf(float x) { return lroundf(x); }
static inline int SDL_snprintf(char *buf, size_t cap, const char *fmt, ...) {
	va_list ap;
	va_start(ap, fmt);
	int r = vsnprintf(buf, cap, fmt, ap);
	va_end(ap);
	return r;
}

void SDL_Log(const char *fmt, ...);
bool SDL_GL_ExtensionSupported(const char *ext);
void *SDL_GL_GetProcAddress(const char *name);
