/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * C's headers as far as the engines go, for the machines where they run
 * without a C library of their own: these four, with the compiler's stddef.h,
 * stdint.h and stdbool.h, name everything that an engine takes from outside.
 * Whoever links one there gives it these functions. For a program of ours on a
 * PC they are in math.c, with what the compiler asks for by itself in divide.c.
 */
#ifndef _ENGINE_LIBC_MATH_H_
#define _ENGINE_LIBC_MATH_H_

#define isfinite(x) __builtin_isfinite(x)
#define isnan(x) __builtin_isnan(x)
#define isunordered(x, y) __builtin_isunordered(x, y)
#define signbit(x) __builtin_signbit(x)

double atan2(double y, double x);
double ceil(double x);
double copysign(double x, double y);
double cos(double x);
double fabs(double x);
double floor(double x);
double frexp(double x, int *exponent);
double log2(double x);
double nearbyint(double x);
double pow(double x, double y);
double sin(double x);
double sqrt(double x);
double tan(double x);
double trunc(double x);

#endif /* _ENGINE_LIBC_MATH_H_ */
