/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * oficina/oficina2/libc: la biblioteca de C pequeña de la oficina 2 de
 * Hispa-Pentium (libc_pentium.c), sobre so.h. */
#ifndef OFI2_MATH_H
#define OFI2_MATH_H
#define OFI_MATH_H
#define M_PI 3.14159265358979323846
#define HUGE_VAL (__builtin_huge_val())
#define INFINITY (__builtin_inff())
#define NAN (__builtin_nanf(""))
#define isnan(x) __builtin_isnan(x)
#define isinf(x) __builtin_isinf(x)
#define isfinite(x) __builtin_isfinite(x)
double sqrt(double);
double floor(double);
double ceil(double);
double fabs(double);
double pow(double, double);
double fmod(double, double);
double cos(double);
double sin(double);
double tan(double);
double acos(double);
double asin(double);
double atan(double);
double atan2(double, double);
double exp(double);
double log(double);
double log10(double);
double log2(double);
double round(double);
double trunc(double);
long lround(double);
double frexp(double, int *);
double ldexp(double, int);
float sqrtf(float);
float floorf(float);
float ceilf(float);
float fabsf(float);
float cosf(float);
float sinf(float);
float powf(float, float);
float fmodf(float, float);
float acosf(float);
float atan2f(float, float);
float roundf(float);
/* (SQLite: las hiperbólicas) */
double cosh(double);
double sinh(double);
double tanh(double);
double acosh(double);
double asinh(double);
double atanh(double);
#endif
