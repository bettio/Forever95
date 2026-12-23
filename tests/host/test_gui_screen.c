/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Where windows go as the screen's size changes, held to what Q105SWCH
 * measured on Windows 95: 640x480 to 800x600 and back, twice, with the
 * taskbar's 28 pixels out of the work area.
 */

#include "gui_screen.h"
#include "host_test.h"

static const RECT small = {0, 0, 640, 452};
static const RECT large = {0, 0, 800, 572};

static bool is(RECT rect, int32_t left, int32_t top, int32_t right, int32_t bottom)
{
    return rect.left == left && rect.top == top && rect.right == right && rect.bottom == bottom;
}

/* One of the probe's windows through its four changes. */
static void follow(const char *what, RECT start, const RECT expected[4])
{
    RECT now = start;

    for (uint32_t change = 0; change < 4; change++) {
        bool grows = change % 2 == 0;

        now = gui_screen_replace(now, grows ? small : large, grows ? large : small);
        host_expect(what, is(now, expected[change].left, expected[change].top,
                             expected[change].right, expected[change].bottom));
    }
}

static void test_measured(void)
{
    static const RECT plain[4] = {
        {50, 51, 290, 211}, {41, 41, 281, 201}, {51, 52, 291, 212}, {42, 42, 282, 202}};
    static const RECT off[4] = {
        {500, 372, 800, 572}, {340, 252, 640, 452}, {425, 319, 725, 519}, {340, 252, 640, 452}};
    static const RECT full[4] = {
        {0, 0, 800, 600}, {0, 0, 640, 452}, {0, 0, 800, 572}, {0, 0, 640, 452}};

    follow("plain moves in proportion", (RECT) {40, 40, 280, 200}, plain);
    follow("off is pushed inside", (RECT) {500, 380, 800, 580}, off);
    follow("full covers the screen, then the work area", (RECT) {0, 0, 640, 480}, full);
}

/* The rule's other sides (PROVISIONAL). */
static void test_rule(void)
{
    const RECT top_bar = {0, 28, 640, 480};
    const RECT top_bar_large = {0, 28, 800, 600};
    const RECT wide = {0, 0, 800, 452};

    host_expect("an area that starts lower moves its windows from the screen's corner",
                is(gui_screen_replace((RECT) {40, 68, 280, 228}, top_bar, top_bar_large), 50, 86,
                   290, 246));
    host_expect("a window past the left goes back in",
                is(gui_screen_replace((RECT) {-60, 40, 180, 200}, small, large), 0, 51, 240, 211));
    host_expect("one side alone growing covers nothing more",
                is(gui_screen_replace((RECT) {0, 0, 640, 452}, small, wide), 0, 0, 640, 452));
    host_expect("a window too large where the area shrinks is cut on both sides",
                is(gui_screen_replace((RECT) {-4, -4, 804, 576}, large, small), 0, 0, 640, 452));
    host_expect("one further right than the new corner does not cover it",
                is(gui_screen_replace((RECT) {8, 0, 648, 452}, small, large), 10, 0, 650, 452));
}

static void test_maximized(void)
{
    const RECT asked = {-4, -4, 804, 576};
    const RECT lower = {0, 28, 800, 600};

    host_expect("the default answer fills the area, its border past the edges",
                is(gui_screen_maximized(asked, large, true), -4, -4, 804, 576));
    host_expect("a larger answer fills it as well, and no more",
                is(gui_screen_maximized(asked, small, true), -4, -4, 644, 456));
    host_expect("a smaller one is kept: the program's window stays within its buffer",
                is(gui_screen_maximized((RECT) {-4, -4, 644, 456}, large, true), -4, -4, 644, 456));
    host_expect("one that covers the width alone is kept",
                is(gui_screen_maximized((RECT) {-4, -4, 804, 456}, large, true), -4, -4, 804, 456));
    host_expect("one placed inside the area is kept",
                is(gui_screen_maximized((RECT) {8, 0, 1008, 800}, large, true), 8, 0, 1008, 800));
    host_expect(
        "a window with no caption goes where it says",
        is(gui_screen_maximized((RECT) {-4, -4, 1028, 772}, small, false), -4, -4, 1028, 772));
    host_expect(
        "an area against the left edge takes the border of the left",
        is(gui_screen_maximized((RECT) {-3, -4, 1000, 900}, lower, true), -3, 25, 803, 603));
    host_expect("one away from it the border of the top",
                is(gui_screen_maximized((RECT) {-3, -4, 1000, 900}, (RECT) {60, 0, 800, 600}, true),
                   56, -4, 804, 604));
}

void test_gui_screen(void)
{
    test_measured();
    test_rule();
    test_maximized();
}
