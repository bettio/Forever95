/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * What an engine in a program of ours takes of a C library
 * (programs/engine/libc), held to this machine's own: to the bit where there is
 * one right answer, and closely where a library may choose its last one. The
 * numbers come from a fixed seed.
 */
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <stdint.h>

#include "engine_test.h"
#include "host_test.h"

#if defined(__x86_64__) || defined(__i386__)

#define SEED UINT64_C(0x2545F4914F6CDD1D)
#define CASES 200000U
#define ANGLE_END 0x1p63
/* The exponents that a double has: 2 to the least is the smallest number there is. */
#define EXPONENT_LEAST (-1074)
#define EXPONENT_MOST 1023
/* The x87's control word has it round upwards. */
#define ROUND_UP 0x0800U

double libc_atan2(double y, double x);
double libc_ceil(double x);
double libc_copysign(double x, double y);
double libc_cos(double x);
double libc_fabs(double x);
double libc_floor(double x);
double libc_frexp(double x, int *exponent);
double libc_log2(double x);
double libc_nearbyint(double x);
double libc_pow(double x, double y);
double libc_sin(double x);
double libc_sqrt(double x);
double libc_tan(double x);
double libc_trunc(double x);
uint64_t libc_udivdi3(uint64_t number, uint64_t divisor);
int64_t libc_divdi3(int64_t number, int64_t divisor);

static uint64_t drawn = SEED;

static uint64_t next(void)
{
    drawn ^= drawn << 13;
    drawn ^= drawn >> 7;
    drawn ^= drawn << 17;

    return drawn;
}

/* Any double: huge, tiny, an infinity, no number. */
static double any(void)
{
    uint64_t bits = next();
    double number;

    memcpy(&number, &bits, sizeof(number));

    return number;
}

/* A number up to 2 to the @p power, with a fraction as often as not. */
static double up_to(int power)
{
    return ldexp((double) (int64_t) next(), power - 63 - (int) (next() % 40U));
}

static bool is_same(double ours, double theirs)
{
    return memcmp(&ours, &theirs, sizeof(ours)) == 0 || (isnan(ours) && isnan(theirs));
}

/* Within two of the last places of a number of @p theirs' size, or of 1 where that is less. */
static bool is_near(double ours, double theirs, double least)
{
    if (!isfinite(theirs)) {
        return is_same(ours, theirs);
    }

    return fabs(ours - theirs) <= 2.0 * DBL_EPSILON * fmax(fabs(theirs), least);
}

static void test_exact(void)
{
    static const struct
    {
        const char *name;
        double (*ours)(double x);
        double (*theirs)(double x);
    } functions[] = {{"fabs", libc_fabs, fabs},    {"nearbyint", libc_nearbyint, nearbyint},
                     {"floor", libc_floor, floor}, {"ceil", libc_ceil, ceil},
                     {"trunc", libc_trunc, trunc}, {"sqrt", libc_sqrt, sqrt}};

    for (size_t at = 0; at < sizeof(functions) / sizeof(functions[0]); at++) {
        uint32_t others = 0;

        for (uint32_t number = 0; number < CASES; number++) {
            double x = number % 2U != 0 ? any() : up_to(40);

            others += !is_same(functions[at].ours(x), functions[at].theirs(x));
        }
        host_expect_u32(functions[at].name, others, 0);
    }

    uint32_t signs = 0;
    uint32_t parts = 0;

    for (uint32_t number = 0; number < CASES; number++) {
        double x = any();
        double y = any();
        int our_exponent = 1;
        int exponent = 1;

        signs += !is_same(libc_copysign(x, y), copysign(x, y));
        parts += isfinite(x) && (!is_same(libc_frexp(x, &our_exponent), frexp(x, &exponent)) ||
                                 our_exponent != exponent);
    }
    host_expect_u32("copysign", signs, 0);
    host_expect_u32("frexp", parts, 0);
}

static void test_near(void)
{
    uint32_t sines = 0;
    uint32_t cosines = 0;
    uint32_t tangents = 0;
    uint32_t angles = 0;
    uint32_t logarithms = 0;
    uint32_t powers = 0;

    for (uint32_t number = 0; number < CASES; number++) {
        double x = up_to(10);
        double y = up_to(10);
        double z = any();

        sines += !is_near(libc_sin(x), sin(x), 1.0);
        cosines += !is_near(libc_cos(x), cos(x), 1.0);
        /* Its size says how near to a pole it is, where the angle's last place counts for more. */
        tangents += !is_near(libc_tan(x), tan(x), 1.0 + tan(x) * tan(x));
        angles += !is_near(libc_atan2(y, x), atan2(y, x), 0);
        logarithms += !is_near(libc_log2(fabs(z)), log2(fabs(z)), 0) ||
                      !is_near(libc_log2(fabs(x)), log2(fabs(x)), 0);
        powers += !is_near(libc_pow(2.0, y), pow(2.0, y), 0) ||
                  !is_near(libc_pow(fabs(x), y / 64.0), pow(fabs(x), y / 64.0), 0);
    }
    host_expect_u32("sin", sines, 0);
    host_expect_u32("cos", cosines, 0);
    host_expect_u32("tan", tangents, 0);
    host_expect_u32("atan2", angles, 0);
    host_expect_u32("log2", logarithms, 0);
    host_expect_u32("pow", powers, 0);
}

static void test_ends(void)
{
    static const double sides[] = {0.0, -0.0, 1.0, -1.0, INFINITY, -INFINITY};
    uint32_t others = 0;
    int exponent = 7;

    for (int power = EXPONENT_LEAST; power <= EXPONENT_MOST; power++) {
        double number = ldexp(1.0, power);

        others += libc_pow(2.0, power) != number || libc_log2(number) != power;
    }
    host_expect_u32("each power of 2, there and back", others, 0);
    others = 0;
    for (size_t y = 0; y < sizeof(sides) / sizeof(sides[0]); y++) {
        for (size_t x = 0; x < sizeof(sides) / sizeof(sides[0]); x++) {
            others += !is_same(libc_atan2(sides[y], sides[x]), atan2(sides[y], sides[x]));
        }
    }
    host_expect_u32("atan2 on every side", others, 0);
    host_expect("2 to an infinity",
                libc_pow(2.0, INFINITY) == INFINITY && is_same(libc_pow(2.0, -INFINITY), 0.0));
    host_expect("2 to what no number can hold",
                libc_pow(2.0, 1.0e9) == INFINITY && is_same(libc_pow(2.0, -1.0e9), 0.0));
    host_expect("2 to no number", isnan(libc_pow(2.0, NAN)));
    host_expect("the logarithm of nothing", libc_log2(0.0) == -INFINITY && isnan(libc_log2(-1.0)));
    host_expect("nothing in two parts", libc_frexp(0.0, &exponent) == 0.0 && exponent == 0);
    host_expect("an infinity in two", libc_frexp(INFINITY, &exponent) == INFINITY && exponent == 0);
    host_expect("an angle too large for the instructions", libc_sin(ANGLE_END) == ANGLE_END &&
                                                               libc_cos(-ANGLE_END) == -ANGLE_END &&
                                                               libc_tan(ANGLE_END) == ANGLE_END);
    host_expect("one just inside", fabs(libc_sin(nextafter(ANGLE_END, 0))) <= 1.0 &&
                                       fabs(libc_cos(nextafter(ANGLE_END, 0))) <= 1.0 &&
                                       libc_tan(nextafter(ANGLE_END, 0)) != ANGLE_END);
    host_expect("the sine of an infinity, and of no number",
                isnan(libc_sin(INFINITY)) && isnan(libc_cos(-INFINITY)) && isnan(libc_tan(NAN)));
}

static void test_divide(void)
{
    static const uint64_t ends[] = {1,
                                    2,
                                    0xFFFFFFFFU,
                                    0x100000000U,
                                    0x100000001U,
                                    INT64_MAX,
                                    UINT64_C(1) << 63,
                                    UINT64_MAX - 1U,
                                    UINT64_MAX};
    uint32_t plain = 0;
    uint32_t with_sign = 0;

    for (uint32_t number = 0; number < CASES; number++) {
        uint64_t divided = next() >> (next() % 64U);
        uint64_t divisor = next() >> (next() % 64U) | 1U;
        int64_t signed_divided = (int64_t) next() >> (next() % 63U);
        int64_t signed_divisor = (int64_t) next() >> (next() % 62U) | 2;

        plain += libc_udivdi3(divided, divisor) != divided / divisor;
        with_sign += libc_divdi3(signed_divided, signed_divisor) != signed_divided / signed_divisor;
    }
    for (size_t at = 0; at < sizeof(ends) / sizeof(ends[0]); at++) {
        for (size_t by = 0; by < sizeof(ends) / sizeof(ends[0]); by++) {
            plain += libc_udivdi3(ends[at], ends[by]) != ends[at] / ends[by];
        }
    }
    host_expect_u32("64 bits divided", plain, 0);
    host_expect_u32("with signs", with_sign, 0);
    host_expect("the lowest by 1", libc_divdi3(INT64_MIN, 1) == INT64_MIN);
}

/*
 * A program may have its x87 round another way. These do as they are called all
 * the same, and leave the program's way as it was.
 */
static void test_other_rounding(void)
{
    uint16_t before;
    uint16_t upwards;
    uint16_t after;
    double nearest;
    double down;

    __asm__ __volatile__("fnstcw %0" : "=m"(before));
    upwards = before | ROUND_UP;
    __asm__ __volatile__("fldcw %0" : : "m"(upwards));
    nearest = libc_nearbyint(2.25);
    down = libc_floor(-2.25);
    __asm__ __volatile__("fnstcw %0" : "=m"(after));
    __asm__ __volatile__("fldcw %0" : : "m"(before));
    host_expect("to the nearest all the same", nearest == 2.0);
    host_expect("downwards all the same", down == -3.0);
    host_expect_u32("the program's own way after it", after, upwards);
}

void test_engine_libc(void)
{
    test_exact();
    test_other_rounding();
    test_near();
    test_ends();
    test_divide();
}

#else

void test_engine_libc(void)
{
    printf("a PC's instructions, and this machine is none: nothing to hold\n");
}

#endif
