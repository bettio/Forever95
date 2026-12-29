/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * math.h's functions on a PC, for an engine in a program of ours, which has no
 * C library: each is an instruction of the x87 or a few. They compute in its 80
 * bits, whatever the engine computes in, and are rounded once, to a double.
 *
 * The control word is a thread's as Windows starts its first one, with 64 bits
 * of precision and to the nearest. An angle of 2 to the 63rd or more comes back
 * as it is, for the instructions do nothing with it.
 */
#include "math.h"

#include <stdint.h>

#define ANGLE_END 0x1p63
#define SIGN UINT64_C(0x8000000000000000)
/* The control word's bits for how to round, and three of their values; 0 is to the nearest. */
#define ROUNDING 0x0C00U
#define ROUND_DOWN 0x0400U
#define ROUND_UP 0x0800U
#define ROUND_TO_ZERO 0x0C00U

typedef union
{
    double value;
    uint64_t bits;
} Double;

double fabs(double x)
{
    Double number = {.value = x};

    number.bits &= ~SIGN;

    return number.value;
}

double copysign(double x, double y)
{
    Double number = {.value = x};
    Double sign = {.value = y};

    number.bits = (number.bits & ~SIGN) | (sign.bits & SIGN);

    return number.value;
}

static double rounded(double x, uint16_t rounding)
{
    uint16_t before;
    uint16_t control;

    __asm__ __volatile__("fnstcw %0" : "=m"(before));
    control = (uint16_t) ((before & ~ROUNDING) | rounding);
    __asm__ __volatile__("fldcw %1\n\tfrndint\n\tfldcw %2" : "+t"(x) : "m"(control), "m"(before));

    return x;
}

double nearbyint(double x)
{
    return rounded(x, 0);
}

double floor(double x)
{
    return rounded(x, ROUND_DOWN);
}

double ceil(double x)
{
    return rounded(x, ROUND_UP);
}

double trunc(double x)
{
    return rounded(x, ROUND_TO_ZERO);
}

/* Not the x87's, whose root of 64 bits would be rounded a second time. */
double sqrt(double x)
{
    __asm__("sqrtsd %0, %0" : "+x"(x));

    return x;
}

/* What the instructions make of @p x where they do nothing: itself, and of an infinity no number.
 */
static double no_angle(double x)
{
    return isfinite(x) ? x : x - x;
}

double sin(double x)
{
    if (!(fabs(x) < ANGLE_END)) {
        return no_angle(x);
    }
    __asm__("fsin" : "+t"(x));

    return x;
}

double cos(double x)
{
    if (!(fabs(x) < ANGLE_END)) {
        return no_angle(x);
    }
    __asm__("fcos" : "+t"(x));

    return x;
}

double tan(double x)
{
    double tangent;
    double one;

    if (!(fabs(x) < ANGLE_END)) {
        return no_angle(x);
    }
    /* It leaves a 1 above the tangent. */
    __asm__("fptan" : "=t"(one), "=u"(tangent) : "0"(x));

    return tangent;
}

double atan2(double y, double x)
{
    double angle;

    __asm__("fpatan" : "=t"(angle) : "0"(x), "u"(y) : "st(1)");

    return angle;
}

double log2(double x)
{
    double power;

    __asm__("fyl2x" : "=t"(power) : "0"(x), "u"(1.0) : "st(1)");

    return power;
}

/* For an x above 0: an engine asks for powers of 2. */
double pow(double x, double y)
{
    long double power;
    long double whole;
    long double part;

    __asm__("fyl2x" : "=t"(power) : "0"((long double) x), "u"((long double) y) : "st(1)");
    whole = power;
    __asm__("frndint" : "+t"(whole));
    /* What is left of an infinity without it is no number, and F2XM1 takes none but -1 to 1. */
    part = whole == power ? 0.0L : power - whole;
    __asm__("f2xm1" : "+t"(part));
    part += 1.0L;
    __asm__("fscale" : "+t"(part) : "u"(whole));

    return (double) part;
}

double frexp(double x, int *exponent)
{
    double part = x;
    double power;

    *exponent = 0;
    if (x == 0.0 || !isfinite(x)) {
        return x;
    }
    __asm__("fxtract" : "=t"(part), "=u"(power) : "0"(x));
    /* The instruction's part is from 1 to 2, C's from a half to 1. */
    *exponent = (int) power + 1;

    return part * 0.5;
}
