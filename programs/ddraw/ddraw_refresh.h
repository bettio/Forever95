/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef DDRAW_REFRESH_H
#define DDRAW_REFRESH_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * The display's refresh, kept from a clock instead of read from a card
 * (ADR-486): each refresh shows its visible lines from the start of its
 * period, then spends the rest of it in the vertical blank. A time is a
 * count of the clock's ticks since it started, and a refresh begins at
 * every whole period of it.
 */
typedef struct DdrawRefresh
{
    uint32_t period;
    uint32_t active;
    uint32_t lines;
} DdrawRefresh;

/**
 * @brief Sets @p refresh up for a clock of @p frequency ticks a second
 *
 * @param rate The refreshes a second
 * @param visible The mode's visible lines
 * @return false for a rate or a size no refresh can have
 */
bool ddraw_refresh_make(DdrawRefresh *refresh, uint32_t frequency, uint32_t rate, uint32_t visible);

/** @brief Whether the vertical blank is under way at @p now */
bool ddraw_refresh_in_blank(const DdrawRefresh *refresh, uint64_t now);

/** @brief The line drawn at @p now, in @p line; false in the vertical blank, @p line untouched */
bool ddraw_refresh_line(const DdrawRefresh *refresh, uint64_t now, uint32_t *line);

/** @brief When the next vertical blank begins, after @p now */
uint64_t ddraw_refresh_blank_begins(const DdrawRefresh *refresh, uint64_t now);

/** @brief When the vertical blank under way at @p now ends, or else the next one */
uint64_t ddraw_refresh_blank_ends(const DdrawRefresh *refresh, uint64_t now);

/**
 * @brief The milliseconds a wait may sleep with @p left counts of a clock of
 *        @p frequency to go, before it gives way until its time
 *
 * Sleep wakes at the scheduler's tick after its time, so a wait sleeps only
 * while more than a tick is left, and then for all but a tick.
 */
uint32_t ddraw_refresh_sleep(uint64_t left, uint32_t frequency);

#ifdef __cplusplus
}
#endif

#endif
