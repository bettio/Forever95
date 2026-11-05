/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "muldiv.h"

#include <stdbool.h>

static uint32_t magnitude(int32_t value)
{
    return value < 0 ? 0U - (uint32_t) value : (uint32_t) value;
}

/*
 * A 64-bit dividend over a 32-bit divisor by shifts: the kernel links no
 * libgcc, and its 64-bit division is a libgcc call.
 */
static uint64_t divide(uint64_t dividend, uint32_t divisor)
{
    uint64_t quotient = 0;
    uint64_t remainder = 0;
    int bit;

    for (bit = 63; bit >= 0; bit--) {
        remainder = (remainder << 1) | ((dividend >> bit) & 1U);
        quotient <<= 1;
        if (remainder >= divisor) {
            remainder -= divisor;
            quotient |= 1U;
        }
    }
    return quotient;
}

int32_t muldiv(int32_t number, int32_t numerator, int32_t denominator)
{
    bool negative = ((number < 0) ^ (numerator < 0) ^ (denominator < 0)) != 0;
    uint32_t divisor = magnitude(denominator);
    uint64_t product;
    uint64_t quotient;

    if (divisor == 0) {
        return -1;
    }
    product = (uint64_t) magnitude(number) * magnitude(numerator);
    quotient = divide(product + divisor / 2U, divisor);
    /*
     * A negative quotient may reach -2^31, which fits (PROVISIONAL: Q42SYS
     * measured only a positive overflow; Q53GAME asks the negative one).
     */
    if (quotient > (negative ? 0x80000000U : 0x7FFFFFFFU)) {
        return -1;
    }
    return negative ? (int32_t) (0U - (uint32_t) quotient) : (int32_t) quotient;
}
