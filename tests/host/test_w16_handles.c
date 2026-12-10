/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <string.h>

#include "w16_handlers.h"

static W16Host host;
static uint32_t live_window;
static uint32_t found_window;
static uint32_t searches;

static bool is_window(void *context, uint32_t hwnd)
{
    (void) context;
    return hwnd == live_window;
}

static bool find_window(void *context, uint16_t low, uint32_t *hwnd_out)
{
    (void) context;
    searches++;
    if (found_window != 0 && (found_window & 0xFFFFU) == low) {
        *hwnd_out = found_window;
        return true;
    }
    return false;
}

static const W16Os os = {.is_window = is_window, .find_window = find_window};

static void start(void)
{
    memset(&host, 0, sizeof(host));
    host.os = &os;
    live_window = 0;
    found_window = 0;
    searches = 0;
}

/* Each kind's low words widen back to their values; 0 stays 0; a newer value takes the place. */
static void test_tables(void)
{
    W16Handles handles;
    uint32_t full = 0;
    uint32_t found = 0;

    memset(&handles, 0, sizeof(handles));
    host_expect_u32("a window's low word", w16_handle_cut(&handles, W16HandleWindow, 0x00030286),
                    0x0286);
    host_expect("found", w16_handle_find(&handles, W16HandleWindow, 0x0286, &full));
    host_expect_u32("its value", full, 0x00030286);
    host_expect("not as a DC", !w16_handle_find(&handles, W16HandleDc, 0x0286, &full));
    host_expect_u32("0 stays 0", w16_handle_cut(&handles, W16HandleDc, 0), 0);
    host_expect("and is never found", !w16_handle_find(&handles, W16HandleDc, 0, &full));
    (void) w16_handle_cut(&handles, W16HandleWindow, 0x00040286);
    (void) w16_handle_find(&handles, W16HandleWindow, 0x0286, &full);
    host_expect_u32("a newer value for the low word", full, 0x00040286);

    /* As many as USER32 has windows, their low words four apart, every one found. */
    for (uint32_t slot = 0; slot < 300; slot++) {
        (void) w16_handle_cut(&handles, W16HandleMenu, (slot << 16) | (0x0801U + 4U * slot));
    }
    for (uint32_t slot = 0; slot < 300; slot++) {
        if (w16_handle_find(&handles, W16HandleMenu, (uint16_t) (0x0801U + 4U * slot), &full) &&
            full == ((slot << 16) | (0x0801U + 4U * slot))) {
            found++;
        }
    }
    host_expect_u32("300 menus, each found", found, 300);
}

/*
 * A window's low word widens to the value last seen while that window lives;
 * else a walk finds the window holding the slot now, and it is kept; else
 * the low word passes as it is. A DC not seen passes as it is.
 */
static void test_widen(void)
{
    start();
    live_window = 0x00010286;
    host_expect_u32("cut", w16_window16(&host, live_window), 0x0286);
    host_expect_u32("widened while it lives", w16_window32(&host, 0x0286), 0x00010286);
    host_expect_u32("with no walk", searches, 0);

    live_window = 0x00020286;
    found_window = 0x00020286;
    host_expect_u32("its slot's window now", w16_window32(&host, 0x0286), 0x00020286);
    host_expect_u32("found by a walk", searches, 1);
    host_expect_u32("then kept", w16_window32(&host, 0x0286), 0x00020286);
    host_expect_u32("with no more walks", searches, 1);

    found_window = 0x0005028A;
    live_window = 0x0005028A;
    host_expect_u32("another process's window", w16_window32(&host, 0x028A), 0x0005028A);
    host_expect_u32("none anywhere passes as it is", w16_window32(&host, 0x0292), 0x0292);
    host_expect_u32("0 stays 0", w16_window32(&host, 0), 0);

    host_expect_u32("a DC cut", w16_object16(&host, W16HandleDc, 0x00070405), 0x0405);
    host_expect_u32("and widened", w16_object32(&host, W16HandleDc, 0x0405), 0x00070405);
    host_expect_u32("a DC not seen passes as it is", w16_object32(&host, W16HandleDc, 0x0409),
                    0x0409);
}

void test_w16_handles(void)
{
    test_tables();
    test_widen();
}
