/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: the public names here are sDDF's (sddf/timer/client.h).
 */

/*
 * sDDF's timer client over the kernel's two calls (ADR-694), which speak in
 * milliseconds and in the counts of the PC's timer. The kernel divides no 64
 * bits, and neither does a component that only wants the time.
 */

#include "sddf/timer/client.h"

#include "forever95/component_abi.h"
#include "runtime.h"

#define NANOSECONDS_PER_MILLISECOND 1000000U

/* Nanoseconds to a count of the timer, 1,000,000,000 over 1,193,182, times 2^20. */
#define COUNT_NS_SHIFT 20U
#define COUNT_NS_SCALED 878806418U

_Static_assert(COMPONENT_TIME_HZ == 1193182U, "the scale is this rate's");

void sddf_timer_set_timeout(unsigned int channel, uint64_t timeout)
{
    uint64_t rounded = timeout + NANOSECONDS_PER_MILLISECOND - 1U;
    uint32_t high = (uint32_t) (rounded >> 32);
    uint32_t milliseconds = COMPONENT_TIMEOUT_MAX;

    /* A quotient of 32 bits, which the processor's own division gives. */
    if (rounded >= timeout && high < NANOSECONDS_PER_MILLISECOND) {
        uint32_t quotient;
        uint32_t remainder;

        __asm__("divl %4"
                : "=a"(quotient), "=d"(remainder)
                : "0"((uint32_t) rounded), "1"(high), "r"(NANOSECONDS_PER_MILLISECOND));
        if (quotient < COMPONENT_TIMEOUT_MAX) {
            milliseconds = quotient;
        }
    }
    runtime_timeout(channel, milliseconds);
}

uint64_t sddf_timer_time_now(unsigned int channel)
{
    uint64_t counts = runtime_time();
    uint64_t high = (counts >> 32) * COUNT_NS_SCALED;
    uint64_t low = (counts & 0xFFFFFFFFU) * COUNT_NS_SCALED;

    (void) channel;

    return (high << (32U - COUNT_NS_SHIFT)) + (low >> COUNT_NS_SHIFT);
}
