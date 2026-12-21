/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "look.h"

#include <stdbool.h>

/* About the share of the screen Windows 98 Setup's sidebar took. */
#define SIDEBAR_TENTHS 3
/*
 * A fraction's two halves are brought within 16 bits before anything is
 * multiplied by them, so no product passes 32 bits: a program here has no
 * 64-bit division to fall back on.
 */
#define SCALE_MOST 0xFFFFU
/*
 * The pace is told once a twentieth of the work and five seconds have gone
 * by: before that, one slow file would set an estimate the rest belies.
 */
#define PACE_FRACTION 20U
#define PACE_MS 5000U
#define MINUTE_MS 60000U

typedef struct SetupLookWriter
{
    char *out;
    uint32_t size;
    uint32_t length;
    bool overrun;
} SetupLookWriter;

int32_t setup_look_sidebar_width(int32_t screen_width)
{
    if (screen_width <= 0) {
        return 0;
    }

    return screen_width * SIDEBAR_TENTHS / 10;
}

SetupLookPlace setup_look_place(int32_t screen_width, int32_t screen_height, int32_t width,
                                int32_t height)
{
    int32_t sidebar = setup_look_sidebar_width(screen_width);
    SetupLookPlace place = {sidebar + (screen_width - sidebar - width) / 2,
                            (screen_height - height) / 2};

    if (place.x + width > screen_width) {
        place.x = screen_width - width;
    }
    if (place.x < 0) {
        place.x = 0;
    }
    if (place.y < 0) {
        place.y = 0;
    }

    return place;
}

static void scale(uint32_t *done, uint32_t *total)
{
    while (*total > SCALE_MOST) {
        *total >>= 1;
        *done >>= 1;
    }
}

int32_t setup_look_fill(int32_t inner, uint32_t done, uint32_t total)
{
    if (inner <= 0 || total == 0) {
        return 0;
    }
    if (done >= total) {
        return inner;
    }
    scale(&done, &total);

    /* With done below total, neither product can pass the bar's width or 32 bits. */
    uint32_t whole = (uint32_t) inner / total;
    uint32_t part = (uint32_t) inner % total;

    return (int32_t) (whole * done + part * done / total);
}

uint32_t setup_look_minutes_left(uint32_t done, uint32_t total, uint32_t elapsed_ms)
{
    if (total == 0 || done >= total) {
        return 0;
    }
    if (done == 0 || elapsed_ms < PACE_MS) {
        return SETUP_LOOK_TIME_UNKNOWN;
    }
    scale(&done, &total);
    if (done == 0 || done * PACE_FRACTION < total) {
        return SETUP_LOOK_TIME_UNKNOWN;
    }

    uint32_t left = total - done;
    uint32_t step_ms = elapsed_ms / done;
    uint32_t spare_ms = elapsed_ms % done;
    uint32_t most_ms = SETUP_LOOK_MINUTES_MOST * MINUTE_MS;

    if (step_ms > most_ms / left) {
        return SETUP_LOOK_MINUTES_MOST;
    }

    uint32_t left_ms = step_ms * left + spare_ms * left / done;
    uint32_t minutes = (left_ms + MINUTE_MS - 1) / MINUTE_MS;

    return minutes > SETUP_LOOK_MINUTES_MOST ? SETUP_LOOK_MINUTES_MOST : minutes;
}

static void put_text(SetupLookWriter *writer, const char *text)
{
    while (*text != '\0') {
        if (writer->length + 1 >= writer->size) {
            writer->overrun = true;
            return;
        }
        writer->out[writer->length++] = *text++;
    }
}

static void put_number(SetupLookWriter *writer, uint32_t number)
{
    char digits[11];
    uint32_t count = 0;

    do {
        digits[count++] = (char) ('0' + number % 10);
        number /= 10;
    } while (number != 0);
    while (count > 0) {
        char digit[2] = {digits[--count], '\0'};

        put_text(writer, digit);
    }
}

void setup_look_time_text(uint32_t minutes, char *out, uint32_t size)
{
    SetupLookWriter writer = {out, size, 0, false};

    if (size == 0) {
        return;
    }
    if (minutes != SETUP_LOOK_TIME_UNKNOWN) {
        put_text(&writer, "Setup will finish in ");
        if (minutes == 0) {
            put_text(&writer, "less than a minute.");
        } else if (minutes == 1) {
            put_text(&writer, "about a minute.");
        } else {
            put_text(&writer, "about ");
            put_number(&writer, minutes);
            put_text(&writer, " minutes.");
        }
    }
    out[writer.overrun ? 0 : writer.length] = '\0';
}
