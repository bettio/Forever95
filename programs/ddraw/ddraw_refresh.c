/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "ddraw_refresh.h"

/*
 * A twentieth of a refresh's lines, and at least one, are its blank: about
 * what a monitor's timings give at the common sizes (628 lines for 600 at
 * 60 Hz). No trace has sampled one: QEMU's VGA toggles its retrace bit at
 * every read, so DirectX 3 there saw half its calls in the blank, waits
 * that returned at once and line 0 (Q106DDRW). PROVISIONAL until a run on
 * QEMU's precise retrace samples a blank.
 */
#define BLANK_SHARE 20U
#define LINES_MAX 8192U

/* The scheduler's tick, 100 Hz. */
#define TICK_MS 10U

/*
 * A 64-bit value divided in 32-bit steps, as DDRAW.DLL links no helper for
 * 64-bit division: the high half's remainder is carried down through the
 * low half a bit at a time. The quotient is exact while it fits 32 bits;
 * the remainder always is.
 */
static uint32_t divide(uint64_t value, uint32_t divisor, uint32_t *rest)
{
    uint32_t low = (uint32_t) value;
    uint32_t remainder = (uint32_t) (value >> 32) % divisor;
    uint32_t quotient = 0;

    for (int bit = 31; bit >= 0; bit--) {
        uint32_t carried = remainder >> 31;

        remainder = (remainder << 1) | ((low >> bit) & 1U);
        quotient <<= 1;
        if (carried != 0 || remainder >= divisor) {
            remainder -= divisor;
            quotient |= 1U;
        }
    }
    *rest = remainder;
    return quotient;
}

static uint32_t phase_of(const DdrawRefresh *refresh, uint64_t now)
{
    uint32_t phase;

    divide(now, refresh->period, &phase);
    return phase;
}

bool ddraw_refresh_make(DdrawRefresh *refresh, uint32_t frequency, uint32_t rate, uint32_t visible)
{
    uint32_t blank;
    uint32_t rest;

    if (rate == 0 || visible == 0 || visible > LINES_MAX) {
        return false;
    }
    blank = visible / BLANK_SHARE != 0 ? visible / BLANK_SHARE : 1U;
    refresh->period = frequency / rate;
    refresh->lines = visible + blank;
    refresh->active = divide((uint64_t) refresh->period * visible, refresh->lines, &rest);
    return refresh->active != 0 && refresh->active < refresh->period;
}

bool ddraw_refresh_in_blank(const DdrawRefresh *refresh, uint64_t now)
{
    return phase_of(refresh, now) >= refresh->active;
}

bool ddraw_refresh_line(const DdrawRefresh *refresh, uint64_t now, uint32_t *line)
{
    uint32_t phase = phase_of(refresh, now);
    uint32_t rest;

    if (phase >= refresh->active) {
        return false;
    }
    *line = divide((uint64_t) phase * refresh->lines, refresh->period, &rest);
    return true;
}

uint64_t ddraw_refresh_blank_begins(const DdrawRefresh *refresh, uint64_t now)
{
    uint32_t phase = phase_of(refresh, now);

    if (phase < refresh->active) {
        return now + (refresh->active - phase);
    }
    return now + (refresh->period - phase) + refresh->active;
}

uint64_t ddraw_refresh_blank_ends(const DdrawRefresh *refresh, uint64_t now)
{
    return now + (refresh->period - phase_of(refresh, now));
}

uint32_t ddraw_refresh_sleep(uint64_t left, uint32_t frequency)
{
    uint32_t per_ms = frequency / 1000U != 0 ? frequency / 1000U : 1U;
    uint32_t rest;
    uint32_t ms;

    if ((left >> 32) / per_ms != 0) {
        return 0xFFFFFFFFU - TICK_MS;
    }
    ms = divide(left, per_ms, &rest);
    return ms > TICK_MS ? ms - TICK_MS : 0;
}
