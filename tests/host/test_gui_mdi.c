/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The multiple document interface's reckoning held to Windows 95's: the
 * client is 592 by 354, a 600 by 400 frame's with a menu (Q40MDI, Q41MDIB).
 */

#include "host_test.h"

#include <stdio.h>
#include <string.h>

#include "gui_mdi.h"

#define CLIENT_WIDTH 592
#define CLIENT_HEIGHT 354

static bool same(RECT a, int32_t left, int32_t top, int32_t right, int32_t bottom)
{
    return a.left == left && a.top == top && a.right == right && a.bottom == bottom;
}

static void test_places(void)
{
    for (uint32_t placed = 0; placed < 8; placed++) {
        int32_t offset = 22 * (int32_t) (placed % 6U);
        char what[80];

        (void) snprintf(what, sizeof(what), "child %u: 482x244 at %d,%d (Q41MDIB mdi lines)",
                        (unsigned int) placed + 1U, (int) offset, (int) offset);
        host_expect(what, same(gui_mdi_default_place(CLIENT_WIDTH, CLIENT_HEIGHT, placed), offset,
                               offset, offset + 482, offset + 244));
    }
    host_expect("a client lower than three steps has every child at its corner, its own size",
                same(gui_mdi_default_place(300, 60, 0), 0, 0, 300, 60) &&
                    same(gui_mdi_default_place(300, 60, 5), 0, 0, 300, 60));
    host_expect("a client with less than no height counts no steps",
                same(gui_mdi_default_place(300, -100, 5), 0, 0, 300, -100));
}

/* @p count times @p letter, in a buffer of the test's own. */
static const char *repeated(char letter, uint32_t count)
{
    static char text[256];

    memset(text, letter, count);
    text[count] = '\0';

    return text;
}

static void test_lines(void)
{
    char text[GUI_MDI_LINE_SIZE];

    gui_mdi_line_text(text, 0, "a");
    host_expect("the first line reads &1 a (Q41MDIB many)", strcmp(text, "&1 a") == 0);
    gui_mdi_line_text(text, 8, "k");
    host_expect("the ninth reads &9 k", strcmp(text, "&9 k") == 0);
    gui_mdi_line_text(text, 1, "");
    host_expect("a child with no title has its number", strcmp(text, "&2 ") == 0);
    gui_mdi_line_text(text, 2, "a&b&");
    host_expect("an & of the title is doubled", strcmp(text, "&3 a&&b&&") == 0);

    gui_mdi_line_text(text, 0, repeated('x', 200));
    host_expect_u32("a long title is cut at 159 characters", (uint32_t) strlen(text), 3 + 159);
    gui_mdi_line_text(text, 0, repeated('&', 200));
    host_expect_u32("a doubled & may take the 160th", (uint32_t) strlen(text), 3 + 160);
}

static void test_title(void)
{
    char text[GUI_MDI_TITLE_SIZE];

    gui_mdi_frame_title(text, "Q41", "a");
    host_expect("the frame's title is its own and the child's (Q41MDIB max)",
                strcmp(text, "Q41 - [a]") == 0);
    gui_mdi_frame_title(text, "Q41", "");
    host_expect("a child with no title adds nothing", strcmp(text, "Q41") == 0);
    gui_mdi_frame_title(text, "", "a");
    host_expect("a frame with no title has none", strcmp(text, "") == 0);

    gui_mdi_frame_title(text, "Q41", repeated('x', 200));
    host_expect("a long child's title is cut for the bracket to fit",
                strlen(text) == 159 && strncmp(text, "Q41 - [xx", 9) == 0 &&
                    strcmp(text + 156, "xx]") == 0);
    gui_mdi_frame_title(text, repeated('y', 154), "abc");
    host_expect("the brackets alone fit after 154 characters", strcmp(text + 153, "y - []") == 0);
    gui_mdi_frame_title(text, repeated('y', 155), "abc");
    host_expect("and not after 155", strcmp(text + 153, "yy") == 0);
    gui_mdi_frame_title(text, repeated('y', 200), "abc");
    host_expect_u32("a long title of the frame's is cut at 159", (uint32_t) strlen(text), 159);
}

static bool bar_is(GuiMdiBar bar, bool shown, int32_t min, int32_t max, int32_t page)
{
    return bar.shown == shown && bar.min == min && bar.max == max && bar.page == page;
}

static GuiMdiBars bars_for(int32_t left, int32_t top, int32_t right, int32_t bottom)
{
    return gui_mdi_bars(CLIENT_WIDTH, CLIENT_HEIGHT, (RECT) {left, top, right, bottom}, true, true);
}

static void test_bars(void)
{
    GuiMdiBars bars = bars_for(0, 0, 650, 370);

    host_expect("a child to 650,370: 0 to 82 across, 0 to 47 down (Q40MDI bars)",
                bar_is(bars.across, true, 0, 82, 72) && bar_is(bars.down, true, 0, 47, 43));

    bars = bars_for(0, 0, 526, 288);
    host_expect("every child inside: no bars, and nothing to range over (Q40MDI bars2)",
                bar_is(bars.across, false, 0, 0, 0) && bar_is(bars.down, false, 0, 0, 0));
    bars = bars_for(0, 0, 0, 0);
    host_expect("no child at all: no bars",
                bar_is(bars.across, false, 0, 0, 0) && bar_is(bars.down, false, 0, 0, 0));
    bars = bars_for(0, 0, CLIENT_WIDTH, CLIENT_HEIGHT);
    host_expect("a child as large as the client needs none",
                !bars.across.shown && !bars.down.shown);

    bars = bars_for(10, 10, 650, 300);
    host_expect("past the right edge alone: one bar, the other's range short of a page",
                bar_is(bars.across, true, 0, 82, 74) && bar_is(bars.down, false, 0, 42, 43));
    bars = bars_for(10, 10, 300, 400);
    host_expect("past the bottom alone: the room the vertical bar takes brings no other",
                bar_is(bars.across, false, 0, 71, 72) && bar_is(bars.down, true, 0, 50, 43));
    bars = bars_for(10, 10, 585, 400);
    host_expect("a child under the vertical bar brings the horizontal one",
                bar_is(bars.across, true, 0, 74, 72) && bar_is(bars.down, true, 0, 50, 43));

    bars = bars_for(-100, 0, 500, 300);
    host_expect("a child past the left edge: the range starts below 0",
                bar_is(bars.across, true, -13, 73, 74) && bar_is(bars.down, false, 0, 42, 43));
    bars = bars_for(0, -20, 500, 300);
    host_expect("and past the top edge",
                bar_is(bars.down, true, -3, 42, 43) && bar_is(bars.across, false, 0, 71, 72));

    /* As tiled children lie, one of them moved to the left (PROVISIONAL). */
    bars = bars_for(-100, 0, 500, CLIENT_HEIGHT);
    host_expect("past the left edge and to the very bottom: both ranges are the whole client's",
                bar_is(bars.across, true, -13, 74, 72) && bar_is(bars.down, true, 0, 45, 43));
    bars = bars_for(-100, 0, 500, CLIENT_HEIGHT - 1);
    host_expect("a pixel short of it they are what the bars leave",
                bar_is(bars.across, true, -13, 71, 72) && bar_is(bars.down, true, 0, 45, 43));
    bars = gui_mdi_bars(175, 294, (RECT) {-2, 2, 155, 294}, true, true);
    host_expect("so two pixels past the left edge are enough for a bar",
                bar_is(bars.across, true, -1, 22, 20) && bar_is(bars.down, true, 0, 37, 35));

    bars = gui_mdi_bars(CLIENT_WIDTH, CLIENT_HEIGHT, (RECT) {0, 0, 650, 370}, false, true);
    host_expect("a client made with no horizontal bar shows none",
                bar_is(bars.across, false, 0, 82, 72) && bar_is(bars.down, true, 0, 47, 45));
    bars = gui_mdi_bars(CLIENT_WIDTH, CLIENT_HEIGHT, (RECT) {0, 0, 650, 370}, true, false);
    host_expect("nor one made with no vertical bar",
                bar_is(bars.across, true, 0, 82, 74) && bar_is(bars.down, false, 0, 47, 43));

    /* What GetScrollInfo tells of a client that has no area (PROVISIONAL). */
    bars = gui_mdi_bars(0, 500, (RECT) {0, 0, 0, 0}, true, true);
    host_expect("a client without a width and without children has ranges all the same",
                bar_is(bars.across, false, 0, -1, 0) && bar_is(bars.down, false, 0, 62, 63));
    bars = gui_mdi_bars(64, -40, (RECT) {-33, 24, 8, 80}, true, true);
    host_expect("with children the ranges are theirs alone",
                bar_is(bars.across, false, -5, 1, 6) && bar_is(bars.down, true, 3, 10, -5));
}

static void test_scrolled(void)
{
    /* The horizontal bar of Q40MDI's client: its last page starts at 11. */
    GuiScrollBar bar = {.min = 0, .max = 82, .page = 72, .pos = 5};

    host_expect_u32("a line is three units", (uint32_t) gui_mdi_scrolled(&bar, GUI_SB_LINEDOWN, 0),
                    8);
    host_expect_u32("back as well", (uint32_t) gui_mdi_scrolled(&bar, GUI_SB_LINEUP, 0), 2);
    host_expect_u32("a page goes no further than the last one",
                    (uint32_t) gui_mdi_scrolled(&bar, GUI_SB_PAGEDOWN, 0), 11);
    host_expect_u32("nor back past the first", (uint32_t) gui_mdi_scrolled(&bar, GUI_SB_PAGEUP, 0),
                    0);
    host_expect_u32("a thumb let go stays",
                    (uint32_t) gui_mdi_scrolled(&bar, GUI_SB_THUMBPOSITION, 9), 9);
    host_expect_u32("one still held moves nothing",
                    (uint32_t) gui_mdi_scrolled(&bar, GUI_SB_THUMBTRACK, 9), 5);
    host_expect_u32("the top is the range's start",
                    (uint32_t) gui_mdi_scrolled(&bar, GUI_SB_TOP, 0), 0);
    host_expect_u32("the bottom is the last page",
                    (uint32_t) gui_mdi_scrolled(&bar, GUI_SB_BOTTOM, 0), 11);

    bar = (GuiScrollBar) {.min = -100, .max = 100, .page = 20, .pos = 0};
    host_expect_u32("a page is one unit less than the page shown",
                    (uint32_t) gui_mdi_scrolled(&bar, GUI_SB_PAGEDOWN, 0), 19);
    host_expect("and back", gui_mdi_scrolled(&bar, GUI_SB_PAGEUP, 0) == -19);
    host_expect("a range that starts below 0 goes to its start",
                gui_mdi_scrolled(&bar, GUI_SB_TOP, 0) == -100);

    /* A program can send the scroll messages where no bar shows (PROVISIONAL). */
    bar = (GuiScrollBar) {0};
    host_expect("with a page of 0 a line goes one unit, a page one unit the other way",
                gui_mdi_scrolled(&bar, GUI_SB_LINEDOWN, 0) == 1 &&
                    gui_mdi_scrolled(&bar, GUI_SB_PAGEUP, 0) == 1 &&
                    gui_mdi_scrolled(&bar, GUI_SB_BOTTOM, 0) == 1 &&
                    gui_mdi_scrolled(&bar, GUI_SB_PAGEDOWN, 0) == 0);
    bar = (GuiScrollBar) {.min = 0, .max = 5, .page = 10, .pos = 0};
    host_expect("a page longer than the range has its last position before the first",
                gui_mdi_scrolled(&bar, GUI_SB_LINEDOWN, 0) == -4 &&
                    gui_mdi_scrolled(&bar, GUI_SB_TOP, 0) == -4 &&
                    gui_mdi_scrolled(&bar, GUI_SB_LINEUP, 0) == 0);
}

void test_gui_mdi(void)
{
    test_places();
    test_lines();
    test_title();
    test_bars();
    test_scrolled();
}
