/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * What a compiler for a PC of 32 bits calls to divide 64 bits, in a program of
 * ours, which has none of the compiler's own library. An engine divides so for
 * a guest's DIV and IDIV of 32 bits.
 */
#include <stdint.h>

#define HALF 32U

uint64_t __udivdi3(uint64_t number, uint64_t divisor);
int64_t __divdi3(int64_t number, int64_t divisor);

/* In two steps, as on paper: what is left of the upper half goes on with the lower one. */
static uint64_t divide_by_half(uint64_t number, uint32_t divisor)
{
    uint32_t upper = (uint32_t) (number >> HALF);
    uint32_t left = upper % divisor;
    uint32_t lower;

    __asm__("divl %2" : "=a"(lower), "+d"(left) : "r"(divisor), "0"((uint32_t) number) : "cc");

    return ((uint64_t) (upper / divisor) << HALF) | lower;
}

uint64_t __udivdi3(uint64_t number, uint64_t divisor)
{
    uint64_t left = number >> HALF;
    uint32_t quotient = 0;

    if (divisor >> HALF == 0) {
        return divide_by_half(number, (uint32_t) divisor);
    }
    for (uint32_t bit = HALF; bit-- != 0;) {
        left = (left << 1) | (number >> bit & 1U);
        quotient <<= 1;
        if (left >= divisor) {
            left -= divisor;
            quotient |= 1U;
        }
    }

    return quotient;
}

static uint64_t size_of(int64_t number)
{
    return number < 0 ? 0U - (uint64_t) number : (uint64_t) number;
}

int64_t __divdi3(int64_t number, int64_t divisor)
{
    uint64_t quotient = __udivdi3(size_of(number), size_of(divisor));

    return (int64_t) ((number < 0) != (divisor < 0) ? 0U - quotient : quotient);
}
