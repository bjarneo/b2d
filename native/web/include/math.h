#pragma once
#include <stdint.h>

#define HUGE_VALF (__builtin_huge_valf())
#define HUGE_VAL  (__builtin_huge_val())
#define INFINITY  (__builtin_inff())
#define NAN       (__builtin_nanf(""))
#define M_PI      3.14159265358979323846

#define isnan(x)    __builtin_isnan(x)
#define isinf(x)    __builtin_isinf(x)
#define isfinite(x) __builtin_isfinite(x)
#define signbit(x)  __builtin_signbit(x)

float sqrtf(float x);
double sqrt(double x);
float fabsf(float x);
double fabs(double x);
float floorf(float x);
double floor(double x);
float ceilf(float x);
double ceil(double x);
float truncf(float x);
double trunc(double x);
float roundf(float x);
double round(double x);
long lroundf(float x);
float copysignf(float x, float y);
double copysign(double x, double y);
float fminf(float a, float b);
float fmaxf(float a, float b);
double fmin(double a, double b);
double fmax(double a, double b);
float sinf(float x);
double sin(double x);
float cosf(float x);
double cos(double x);
float tanf(float x);
double tan(double x);
float asinf(float x);
double asin(double x);
float acosf(float x);
double acos(double x);
float atanf(float x);
double atan(double x);
float atan2f(float y, float x);
double atan2(double y, double x);
float powf(float a, float b);
double pow(double a, double b);
float expf(float x);
double exp(double x);
float exp2f(float x);
float logf(float x);
double log(double x);
float log2f(float x);
float fmodf(float a, float b);
double fmod(double a, double b);
float hypotf(float a, float b);
double hypot(double a, double b);
float ldexpf(float x, int e);
float frexpf(float x, int *e);
float cbrtf(float x);
float sinhf(float x);
float coshf(float x);
float tanhf(float x);
float remainderf(float a, float b);
double remainder(double a, double b);
float rintf(float x);
double rint(double x);
float fmaf(float a, float b, float c);
double fma(double a, double b, double c);
