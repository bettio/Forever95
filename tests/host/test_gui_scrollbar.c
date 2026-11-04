/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The scroll bar's rules held to Windows 95's own trace,
 * w95tests/REF/OSR2/RESULTS/AUTO/Q23SCROL.TXT: the probe's calls are made
 * again on two bars and every GetScrollInfo it printed is compared; the
 * thumb in every bar column it read pixel by pixel is found and compared
 * with the layout; and the positions its thumb drag reported are what the
 * dragged thumb stands for.
 */

#include "host_test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gui_frame.h"
#include "gui_scrollbar.h"

#define STRINGIFY_VALUE(x) #x
#define STRINGIFY(x) STRINGIFY_VALUE(x)
#define TRACE_PATH STRINGIFY(FOREVER95_W95T_RESULTS) "/Q23SCROL.TXT"

/* Q23's client was 197 high with both bars: the vertical bar's length. */
#define V_LENGTH 197

static char trace[262144];

static bool load_trace(void)
{
    FILE *file = fopen(TRACE_PATH, "rb");

    if (file == NULL) {
        return false;
    }

    size_t size = fread(trace, 1, sizeof(trace) - 1, file);

    trace[size] = '\0';
    fclose(file);

    return size > 0 && size < sizeof(trace) - 1;
}

/* A field's number on the line that starts at @p line, or @p fallback. */
static long field(const char *line, const char *key, long fallback)
{
    char pattern[32];
    const char *end = strchr(line, '\n');
    const char *found;

    snprintf(pattern, sizeof(pattern), "|%s=", key);
    found = strstr(line, pattern);
    if (found == NULL || (end != NULL && found > end)) {
        return fallback;
    }

    return strtol(found + strlen(pattern), NULL, 10);
}

static const char *info_line(const char *at, const char *bar)
{
    char prefix[64];

    snprintf(prefix, sizeof(prefix), "Q23SCROL|info|at=%s|bar=%s|", at, bar);

    return strstr(trace, prefix);
}

static void expect_info(const char *at, const char *name, const GuiScrollBar *bar)
{
    const char *line = info_line(at, name);
    char message[96];

    snprintf(message, sizeof(message), "info %s %s is in the trace", at, name);
    host_expect(message, line != NULL);
    if (line == NULL) {
        return;
    }

    snprintf(message, sizeof(message), "%s %s min", at, name);
    host_expect_u32(message, (uint32_t) bar->min, (uint32_t) field(line, "min", -1));
    snprintf(message, sizeof(message), "%s %s max", at, name);
    host_expect_u32(message, (uint32_t) bar->max, (uint32_t) field(line, "max", -1));
    snprintf(message, sizeof(message), "%s %s page", at, name);
    host_expect_u32(message, bar->page, (uint32_t) field(line, "page", -1));
    snprintf(message, sizeof(message), "%s %s pos", at, name);
    host_expect_u32(message, (uint32_t) bar->pos, (uint32_t) field(line, "pos", -1));
    /* Windows 95 answered 0 here, where the position was 10: not explained. */
    if (strcmp(at, "disable_both") != 0) {
        snprintf(message, sizeof(message), "%s %s track", at, name);
        host_expect_u32(message, (uint32_t) bar->track, (uint32_t) field(line, "track", -1));
    }
}

static gui_scroll_visibility_t set(GuiScrollBar *bar, uint32_t mask, int32_t min, int32_t max,
                                   uint32_t page, int32_t pos, int32_t *answer)
{
    GuiScrollChange change = {mask, min, max, page, pos};
    gui_scroll_visibility_t visibility;
    int32_t result = gui_scrollbar_set(bar, &change, &visibility);

    if (answer != NULL) {
        *answer = result;
    }

    return visibility;
}

static int32_t set_pos(GuiScrollBar *bar, int32_t pos)
{
    int32_t old = bar->pos;

    (void) set(bar, GUI_SIF_POS, 0, 0, 0, pos, NULL);

    return old;
}

static gui_scroll_visibility_t set_range(GuiScrollBar *bar, int32_t min, int32_t max)
{
    return set(bar, GUI_SIF_RANGE, min, max, 0, 0, NULL);
}

#define SIF_ALL (GUI_SIF_RANGE | GUI_SIF_PAGE | GUI_SIF_POS | GUI_SIF_TRACKPOS)

/* The probe's calls, in its order; each loop ends as a press's does. */
static void test_calls(void)
{
    GuiScrollBar v;
    GuiScrollBar h;
    int32_t answer;

    gui_scrollbar_init(&v);
    gui_scrollbar_init(&h);
    expect_info("created", "v", &v);
    expect_info("created", "h", &h);

    host_expect("SetScrollRange keeps a bar with a range shown",
                set_range(&v, 0, 50) == GuiScrollShow);
    expect_info("range", "v", &v);
    host_expect_u32("SetScrollPos answers the old pos", (uint32_t) set_pos(&v, 25), 0);
    expect_info("pos", "v", &v);

    (void) set(&v, GUI_SIF_RANGE | GUI_SIF_PAGE | GUI_SIF_POS, 0, 99, 25, 10, &answer);
    host_expect_u32("SetScrollInfo answers the new pos", (uint32_t) answer, 10);
    expect_info("info", "v", &v);
    (void) set(&v, GUI_SIF_POS, 0, 0, 0, 90, &answer);
    host_expect_u32("the pos is clamped to max - page + 1", (uint32_t) answer, 75);
    expect_info("clamp", "v", &v);
    host_expect("a page alone changes no visibility",
                set(&v, GUI_SIF_PAGE, 0, 0, 0, 0, &answer) == GuiScrollKeep);
    host_expect_u32("page 0 keeps the pos", (uint32_t) answer, 75);
    expect_info("page0", "v", &v);

    host_expect("a page past the range hides the bar",
                set(&v, GUI_SIF_PAGE, 0, 0, 100, 0, &answer) == GuiScrollHide);
    host_expect_u32("and resets its pos", (uint32_t) answer, 0);
    expect_info("pagebig", "v", &v);
    host_expect("SIF_DISABLENOSCROLL disables instead of hiding",
                set(&v, GUI_SIF_PAGE | GUI_SIF_DISABLENOSCROLL, 0, 0, 100, 0, NULL) ==
                    GuiScrollKeep);
    host_expect_u32("both arrows disabled", v.disabled, GUI_ESB_DISABLE_BOTH);
    expect_info("disablenoscroll", "v", &v);
    host_expect("every field set shows the bar again",
                set(&v, SIF_ALL, 0, 99, 25, 10, &answer) == GuiScrollShow);
    host_expect_u32("restore answers 10", (uint32_t) answer, 10);
    host_expect_u32("and enables it", v.disabled, 0);
    expect_info("restore", "v", &v);

    host_expect("range 0..0 hides h", set_range(&h, 0, 0) == GuiScrollHide);
    expect_info("range0", "h", &h);
    host_expect("range 0..100 shows it", set_range(&h, 0, 100) == GuiScrollShow);
    expect_info("range100", "h", &h);

    host_expect("DISABLE_BOTH changes", gui_scrollbar_enable(&v, GUI_ESB_DISABLE_BOTH));
    host_expect("DISABLE_BOTH again does not", !gui_scrollbar_enable(&v, GUI_ESB_DISABLE_BOTH));
    expect_info("disable_both", "v", &v);
    host_expect("ENABLE_BOTH changes", gui_scrollbar_enable(&v, 0));
    host_expect("DISABLE_UP changes", gui_scrollbar_enable(&v, GUI_ESB_DISABLE_LTUP));
    host_expect("ENABLE_BOTH changes again", gui_scrollbar_enable(&v, 0));
    expect_info("hide_v", "v", &v);

    (void) set(&v, SIF_ALL, 0, 99, 25, 10, NULL);
    (void) set_pos(&v, 11);
    gui_scrollbar_end_tracking(&v);
    expect_info("arrow_click", "v", &v);
    expect_info("arrow_click", "h", &h);

    for (int32_t pos = 12; pos <= 15; pos++) {
        (void) set_pos(&v, pos);
    }
    gui_scrollbar_end_tracking(&v);
    expect_info("arrow_hold", "v", &v);

    (void) set(&v, GUI_SIF_POS, 0, 0, 0, 0, NULL);
    (void) set_pos(&v, 25);
    (void) set_pos(&v, 50);
    gui_scrollbar_end_tracking(&v);
    expect_info("page_hold", "v", &v);

    (void) set(&v, SIF_ALL, 0, 99, 50, 0, NULL);
    (void) set_pos(&v, 0);
    (void) set_pos(&v, 12);
    (void) set_pos(&v, 0);
    (void) set_pos(&v, 18);
    (void) set_pos(&v, 18);
    gui_scrollbar_end_tracking(&v);
    expect_info("thumb_drag", "v", &v);

    (void) set(&h, SIF_ALL, 0, 99, 25, 10, NULL);
    (void) set_pos(&h, 11);
    gui_scrollbar_end_tracking(&h);
    expect_info("hbar_click", "v", &v);
    expect_info("hbar_click", "h", &h);

    (void) gui_scrollbar_enable(&v, GUI_ESB_DISABLE_BOTH);
    expect_info("disabled_click", "v", &v);
    (void) gui_scrollbar_enable(&v, 0);

    (void) set(&v, SIF_ALL, 0, 99, 25, 10, NULL);
    (void) set_pos(&v, 11);
    gui_scrollbar_end_tracking(&v);
    (void) set_pos(&v, 12);
    gui_scrollbar_end_tracking(&v);
    expect_info("dbl_arrow", "v", &v);
}

/*
 * Q22MEMO's box sets its bars with SIF_DISABLENOSCROLL and a page of the
 * lines it shows, ten, or its format width, 270: the page is clamped to the
 * range (empty 0,0,1,0; five lines 0,4,5,0; a 56-pixel line 0,56,57,0), and
 * a bar with nothing to scroll is disabled, not hidden.
 */
static void test_box_bars(void)
{
    const uint32_t mask = GUI_SIF_RANGE | GUI_SIF_PAGE | GUI_SIF_POS | GUI_SIF_DISABLENOSCROLL;
    GuiScrollBar bar;

    gui_scrollbar_init(&bar);
    host_expect("an empty box's bar is not hidden",
                set(&bar, mask, 0, 0, 10, 0, NULL) == GuiScrollKeep);
    host_expect_u32("its page is clamped to one", bar.page, 1);
    host_expect_u32("and both arrows are disabled", bar.disabled, GUI_ESB_DISABLE_BOTH);
    (void) set(&bar, mask, 0, 4, 10, 0, NULL);
    host_expect_u32("five lines in ten clamp the page to five", bar.page, 5);
    host_expect_u32("still with nothing to scroll", bar.disabled, GUI_ESB_DISABLE_BOTH);
    host_expect("thirty lines in ten show the bar",
                set(&bar, mask, 0, 29, 10, 0, NULL) == GuiScrollShow);
    host_expect_u32("and enable it", bar.disabled, 0);
    (void) set(&bar, mask, 0, 56, 270, 0, NULL);
    host_expect_u32("a 56-pixel line in 270 clamps the page to 57", bar.page, 57);
}

static GuiScrollBar bar_of(int32_t min, int32_t max, uint32_t page, int32_t pos, uint32_t disabled)
{
    GuiScrollBar bar = {min, max, page, pos, 0, disabled};

    return bar;
}

/*
 * A column's pixels from its run-length "run" lines, one colour code each.
 * A run's count can be cut between two values or two lines, so the values
 * are joined before they are read.
 */
static size_t column_pixels(const char *name, char *pixels, size_t capacity)
{
    static char runs[2048];
    char prefix[64];
    size_t joined = 0;
    size_t used = 0;

    snprintf(prefix, sizeof(prefix), "Q23SCROL|run|f=%s|part=", name);
    for (const char *line = strstr(trace, prefix); line != NULL; line = strstr(line + 1, prefix)) {
        const char *end = strchr(line, '\n');

        for (const char *key = strstr(line, "|r"); key != NULL && (end == NULL || key < end);
             key = strstr(key + 1, "|r")) {
            for (const char *run = strchr(key, '=') + 1;
                 *run != '|' && *run != '\n' && *run != '\r' && *run != '\0' &&
                 joined + 1 < sizeof(runs);
                 run++) {
                runs[joined++] = *run;
            }
        }
    }
    runs[joined] = '\0';

    for (const char *run = runs; *run != '\0';) {
        char code = *run++;
        long count = strtol(run, (char **) &run, 10);

        for (long i = 0; i < count && used < capacity; i++) {
            pixels[used++] = code;
        }
    }

    return used;
}

/*
 * The thumb in a column between the arrows: a raised block, light grey with
 * the 3D light colour (no letter of its own) then white at its top and grey
 * then black at its bottom, where the track around it alternates light grey
 * and white.
 */
static bool find_thumb(const char *pixels, size_t length, int32_t *top, int32_t *size)
{
    for (size_t at = GUI_SCROLL_SIZE; at + 3 < length - GUI_SCROLL_SIZE; at++) {
        if (pixels[at] != '?' || pixels[at + 1] != 'W' || pixels[at + 2] != 'S' ||
            pixels[at + 3] != 'S') {
            continue;
        }

        size_t end = at + 2;

        while (end < length && pixels[end] == 'S') {
            end++;
        }
        if (end + 1 < length && pixels[end] == 'G' && pixels[end + 1] == 'K') {
            *top = (int32_t) at;
            *size = (int32_t) (end + 2 - at);
            return true;
        }
    }

    return false;
}

static void expect_column(const char *name, GuiScrollBar bar)
{
    static char pixels[1024];
    char message[96];
    size_t length = column_pixels(name, pixels, sizeof(pixels));
    GuiScrollLayout layout = gui_scrollbar_layout(&bar, V_LENGTH);
    int32_t top = 0;
    int32_t size = 0;
    bool found = find_thumb(pixels, length, &top, &size);

    snprintf(message, sizeof(message), "column %s is the bar's length", name);
    host_expect_u32(message, (uint32_t) length, V_LENGTH);
    snprintf(message, sizeof(message), "column %s has a thumb as laid out", name);
    host_expect(message, found == layout.has_thumb);
    if (!found || !layout.has_thumb) {
        return;
    }
    snprintf(message, sizeof(message), "column %s thumb top", name);
    host_expect_u32(message, (uint32_t) layout.thumb_top, (uint32_t) top);
    snprintf(message, sizeof(message), "column %s thumb size", name);
    host_expect_u32(message, (uint32_t) layout.thumb_size, (uint32_t) size);
}

static void test_columns(void)
{
    expect_column("range", bar_of(0, 50, 0, 0, 0));
    expect_column("pos", bar_of(0, 50, 0, 25, 0));
    expect_column("info", bar_of(0, 99, 25, 10, 0));
    expect_column("clamp", bar_of(0, 99, 25, 75, 0));
    expect_column("page0", bar_of(0, 99, 0, 75, 0));

    expect_column("disabled", bar_of(0, 99, 25, 10, GUI_ESB_DISABLE_BOTH));
    expect_column("enabled", bar_of(0, 99, 25, 10, 0));
    expect_column("page_hold_before", bar_of(0, 99, 25, 0, 0));
    expect_column("thumb_before", bar_of(0, 99, 50, 0, 0));
    expect_column("thumb_after", bar_of(0, 99, 50, 18, 0));
}

/*
 * The drag: the press in the thumb, then the pointer 20 pixels down (two
 * queued moves of 10 read as one), 150 to the side, and back 10 further.
 */
static void test_drag(void)
{
    GuiScrollBar bar = bar_of(0, 99, 50, 0, 0);
    GuiScrollLayout layout = gui_scrollbar_layout(&bar, V_LENGTH);
    static const struct
    {
        int32_t moved;
        long reported;
    } steps[] = {{0, 0}, {20, 12}, {30, 18}};
    char message[96];
    /* The press reports the thumb where it was, so the first is 0. */
    long measured[3] = {0, -1, -1};
    size_t found = 1;

    for (const char *line = strstr(trace, "Q23SCROL|moved|bar=v|code=5|"); line != NULL;
         line = strstr(line + 1, "Q23SCROL|moved|bar=v|code=5|")) {
        long track = field(line, "track", -1);

        if (track > 0 && found < 3) {
            measured[found++] = track;
        }
    }
    host_expect_u32("the drag reported two positions past the first", (uint32_t) found, 3);

    for (size_t i = 0; i < sizeof(steps) / sizeof(steps[0]); i++) {
        snprintf(message, sizeof(message), "thumb moved %d is the trace's position",
                 steps[i].moved);
        host_expect_u32(message, (uint32_t) measured[i], (uint32_t) steps[i].reported);
        snprintf(message, sizeof(message), "thumb moved %d stands for %ld", steps[i].moved,
                 steps[i].reported);
        host_expect_u32(
            message,
            (uint32_t) gui_scrollbar_thumb_value(&bar, V_LENGTH, layout.thumb_top + steps[i].moved),
            (uint32_t) steps[i].reported);
    }
    host_expect_u32("a thumb past the end is the last position",
                    (uint32_t) gui_scrollbar_thumb_value(&bar, V_LENGTH, V_LENGTH), 50);
    host_expect_u32("a thumb above the track is the first",
                    (uint32_t) gui_scrollbar_thumb_value(&bar, V_LENGTH, 0), 0);

    RECT vbar = {316, 63, 332, 260};

    host_expect("on the bar is in reach", gui_scrollbar_in_reach(vbar, true, 324, 120));
    host_expect("150 pixels to the side is not", !gui_scrollbar_in_reach(vbar, true, 174, 120));
    host_expect("100 pixels to the side is", gui_scrollbar_in_reach(vbar, true, 224, 120));
    host_expect("40 pixels past the end is not", !gui_scrollbar_in_reach(vbar, true, 324, 300));
}

static void test_parts(void)
{
    GuiScrollBar bar = bar_of(0, 99, 25, 10, 0);
    GuiScrollLayout layout = gui_scrollbar_layout(&bar, V_LENGTH);

    host_expect("0 is the up arrow", gui_scrollbar_part(&layout, 0) == GuiScrollPartLineUp);
    host_expect("15 is the up arrow", gui_scrollbar_part(&layout, 15) == GuiScrollPartLineUp);
    host_expect("16 is the page above the thumb",
                gui_scrollbar_part(&layout, 16) == GuiScrollPartPageUp);
    host_expect("the thumb", gui_scrollbar_part(&layout, layout.thumb_top) == GuiScrollPartThumb);
    host_expect("below the thumb pages down",
                gui_scrollbar_part(&layout, layout.thumb_top + layout.thumb_size) ==
                    GuiScrollPartPageDown);
    host_expect("the last pixel is the down arrow",
                gui_scrollbar_part(&layout, V_LENGTH - 1) == GuiScrollPartLineDown);
    host_expect("past the end is nothing",
                gui_scrollbar_part(&layout, V_LENGTH) == GuiScrollPartNone);
    host_expect_u32("the down arrow sends SB_LINEDOWN",
                    gui_scrollbar_part_code(GuiScrollPartLineDown), GUI_SB_LINEDOWN);

    GuiScrollLayout short_bar = gui_scrollbar_layout(&bar, 20);

    host_expect("a bar too short for two arrows has no thumb", !short_bar.has_thumb);
    host_expect_u32("and halves its arrows", (uint32_t) short_bar.arrow, 10);

    GuiScrollBar tiny = bar_of(0, 9999, 1, 0, 0);

    host_expect_u32("a small page gets the smallest thumb",
                    (uint32_t) gui_scrollbar_layout(&tiny, V_LENGTH).thumb_size,
                    GUI_SCROLL_MIN_THUMB);

    GuiScrollBar huge = bar_of(0, 0x7FFFFFFE, 0, 0x40000000, 0);

    host_expect_u32("a huge range lays out without overflow",
                    (uint32_t) gui_scrollbar_layout(&huge, V_LENGTH).thumb_top,
                    (uint32_t) (GUI_SCROLL_SIZE + 75));
}

/*
 * Q23SCROL's WM_NCHITTEST spots, each from the vertical bar's left and the
 * client's top, from the client's left and the horizontal bar's top, or
 * from the size box's top left: the window was 40,40..360,280 with its
 * client at 4,23 in it, 296 by 197.
 */
static void test_hits(void)
{
    static const struct
    {
        const char *name;
        int from;
        int32_t dx;
        int32_t dy;
    } spots[] = {
        {"v_top", 1, 8, 2},        {"v_arrow", 1, 8, 8},     {"v_mid", 1, 8, 90},
        {"v_left", 1, 0, 90},      {"v_right", 1, 15, 90},   {"client_edge", 1, -1, 90},
        {"frame", 1, 16, 90},      {"h_arrow", 0, 8, 8},     {"h_mid", 0, 120, 8},
        {"h_top", 0, 120, 0},      {"h_bottom", 0, 120, 15}, {"box", 2, 8, 8},
        {"box_corner", 2, 15, 15}, {"box_origin", 2, 0, 0},
    };
    const uint32_t style = 0x00FF0000U;
    RECT window = {40, 40, 360, 280};
    RECT client = {44, 63, 340, 260};
    char prefix[64];
    char message[96];

    for (size_t i = 0; i < sizeof(spots) / sizeof(spots[0]); i++) {
        int32_t x = spots[i].from == 0 ? client.left : client.right;
        int32_t y = spots[i].from == 1 ? client.top : client.bottom;

        snprintf(prefix, sizeof(prefix), "Q23SCROL|hit|at=%s|", spots[i].name);

        const char *line = strstr(trace, prefix);

        snprintf(message, sizeof(message), "hit %s is in the trace", spots[i].name);
        host_expect(message, line != NULL);
        if (line == NULL) {
            continue;
        }
        snprintf(message, sizeof(message), "hit %s", spots[i].name);
        host_expect_u32(message,
                        gui_frame_hit_test(style, window, client, x + spots[i].dx, y + spots[i].dy),
                        (uint32_t) field(line, "r", -1));
    }
    host_expect_u32("the size box of a window that cannot be sized does nothing",
                    gui_frame_hit_test(0x00300000U, client, (RECT) {44, 63, 324, 244}, 330, 250),
                    HTBORDER);
}

static bool same_rect(RECT got, RECT want)
{
    return got.left == want.left && got.top == want.top && got.right == want.right &&
           got.bottom == want.bottom;
}

/* A control with an alignment style is the system's thickness against the side it names. */
static void test_control_rect(void)
{
    RECT asked = {20, 100, 120, 130};
    RECT square = {20, 100, 50, 130};

    host_expect("a plain bar keeps its rectangle",
                same_rect(gui_scrollbar_control_rect(SBS_HORZ, asked), asked));
    host_expect("SBS_TOPALIGN",
                same_rect(gui_scrollbar_control_rect(SBS_HORZ | SBS_TOPALIGN, asked),
                          (RECT) {20, 100, 120, 116}));
    host_expect("SBS_BOTTOMALIGN",
                same_rect(gui_scrollbar_control_rect(SBS_HORZ | SBS_BOTTOMALIGN, asked),
                          (RECT) {20, 114, 120, 130}));
    host_expect("SBS_LEFTALIGN",
                same_rect(gui_scrollbar_control_rect(SBS_VERT | SBS_LEFTALIGN, asked),
                          (RECT) {20, 100, 36, 130}));
    host_expect("SBS_RIGHTALIGN",
                same_rect(gui_scrollbar_control_rect(SBS_VERT | SBS_RIGHTALIGN, asked),
                          (RECT) {104, 100, 120, 130}));
    host_expect("a plain size box keeps its rectangle",
                same_rect(gui_scrollbar_control_rect(SBS_SIZEBOX, square), square));
    host_expect("a size box in the top left corner",
                same_rect(gui_scrollbar_control_rect(SBS_SIZEBOX | SBS_SIZEBOXTOPLEFTALIGN, square),
                          (RECT) {20, 100, 36, 116}));
    host_expect(
        "a size grip in the bottom right corner",
        same_rect(gui_scrollbar_control_rect(SBS_SIZEGRIP | SBS_SIZEBOXBOTTOMRIGHTALIGN, square),
                  (RECT) {34, 114, 50, 130}));
}

static void test_keys(void)
{
    uint32_t code = 99;

    host_expect("Left is a line back",
                gui_scrollbar_key_code(VK_LEFT, &code) && code == GUI_SB_LINEUP);
    host_expect("Down a line on",
                gui_scrollbar_key_code(VK_DOWN, &code) && code == GUI_SB_LINEDOWN);
    host_expect("Page Down a page",
                gui_scrollbar_key_code(VK_NEXT, &code) && code == GUI_SB_PAGEDOWN);
    host_expect("Home the top", gui_scrollbar_key_code(VK_HOME, &code) && code == GUI_SB_TOP);
    host_expect("End the bottom", gui_scrollbar_key_code(VK_END, &code) && code == GUI_SB_BOTTOM);
    host_expect("Tab is no bar's", !gui_scrollbar_key_code(VK_TAB, &code));
}

void test_gui_scrollbar(void)
{
    host_expect("the Q23SCROL trace is readable", load_trace());
    test_calls();
    test_box_bars();
    test_columns();
    test_drag();
    test_parts();
    test_hits();
    test_control_rect();
    test_keys();
}
