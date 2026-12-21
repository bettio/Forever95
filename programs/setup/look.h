/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The arithmetic of Setup's screen, laid out in the manner of Windows 98's
 * Setup (ADR-600): how wide the sidebar of steps is, where the wizard goes
 * beside it, how much of a progress bar is filled, and how long the copying
 * has left, said in the sidebar. No Windows call, so the host tests hold it.
 */

#ifndef _LOOK_H_
#define _LOOK_H_

#include <stdint.h>

/* The minutes left while the pace is not known yet. */
#define SETUP_LOOK_TIME_UNKNOWN 0xFFFFFFFFU
/* Past this many minutes the estimate says no more. */
#define SETUP_LOOK_MINUTES_MOST 999U
/* Room for the longest sentence setup_look_time_text writes, with its end. */
#define SETUP_LOOK_TIME_TEXT_SIZE 48U

typedef struct SetupLookPlace
{
    int32_t x;
    int32_t y;
} SetupLookPlace;

/**
 * @brief The sidebar's width on a screen @p screen_width pixels wide
 */
int32_t setup_look_sidebar_width(int32_t screen_width);

/**
 * @brief Where a window @p width by @p height goes: in the middle of the
 *        screen's part right of the sidebar, and never off the screen
 */
SetupLookPlace setup_look_place(int32_t screen_width, int32_t screen_height, int32_t width,
                                int32_t height);

/**
 * @brief How many of a bar's @p inner pixels are filled once @p done of
 *        @p total steps are
 */
int32_t setup_look_fill(int32_t inner, uint32_t done, uint32_t total);

/**
 * @brief The whole minutes left at the pace of the @p elapsed_ms so far,
 *        rounded up; SETUP_LOOK_TIME_UNKNOWN until the pace can be told
 */
uint32_t setup_look_minutes_left(uint32_t done, uint32_t total, uint32_t elapsed_ms);

/**
 * @brief The sidebar's sentence for @p minutes left into @p out: empty when
 *        they are not known, or when @p size cannot hold the sentence
 */
void setup_look_time_text(uint32_t minutes, char *out, uint32_t size);

#endif
