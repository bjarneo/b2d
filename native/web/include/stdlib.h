#pragma once
#include <stddef.h>
#include <stdint.h>

#define EXIT_SUCCESS 0
#define EXIT_FAILURE 1

void *malloc(size_t n);
void *calloc(size_t count, size_t size);
void *realloc(void *ptr, size_t n);
void free(void *ptr);
void *aligned_alloc(size_t align, size_t size);
void abort(void);
void exit(int code);
int abs(int x);
long labs(long x);
long long llabs(long long x);
int atoi(const char *s);
long strtol(const char *s, char **end, int base);
unsigned long strtoul(const char *s, char **end, int base);
float strtof(const char *s, char **end);
double strtod(const char *s, char **end);
void qsort(void *base, size_t n, size_t size, int (*cmp)(const void *, const void *));
const char *getenv(const char *name);
