/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * How a DC maps points: Q119MAP's calls made again in the probe's order, each
 * line it would print held to the line Windows 95 printed, read from the trace
 * itself (w95tests/REF/OSR2/RESULTS/AUTO/Q119MAP.TXT). Then how it maps sizes:
 * the stock fonts' numbers, the pens' widths and a clip region's moves in
 * Q119MTX's trace. Then what neither shows: the drawing calls' 32 bits where
 * nothing is scaled, and a viewport of MM_ISOTROPIC that would come to nothing.
 */

#include "host_test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gui_mapping.h"

#define STRINGIFY_VALUE(x) #x
#define STRINGIFY(x) STRINGIFY_VALUE(x)
#define TRACE_PATH STRINGIFY(FOREVER95_W95T_RESULTS) "/Q119MAP.TXT"
#define SIZES_PATH STRINGIFY(FOREVER95_W95T_RESULTS) "/Q119MTX.TXT"

#define LINE_LENGTH 256

static FILE *trace;

/* What the probe would print next, held to the trace's next line. */
static void expect_line(const char *line)
{
    static char windows95[LINE_LENGTH];

    if (fgets(windows95, sizeof(windows95), trace) == NULL) {
        windows95[0] = '\0';
    }
    windows95[strcspn(windows95, "\r\n")] = '\0';
    host_expect_string("Q119MAP", line, windows95);
}

static void expect_state(const char *name, const GuiMapping *m)
{
    char line[LINE_LENGTH];

    snprintf(line, sizeof(line), "Q119MAP|state|f=%s|m=%u|we=%d,%d|ve=%d,%d|wo=%d,%d|vo=%d,%d",
             name, (unsigned) m->mode, (int) m->x.window_extent, (int) m->y.window_extent,
             (int) m->x.viewport_extent, (int) m->y.viewport_extent, (int) m->x.window_origin,
             (int) m->y.window_origin, (int) m->x.viewport_origin, (int) m->y.viewport_origin);
    expect_line(line);
}

static void set_mode(const char *name, GuiMapping *m, uint32_t mode)
{
    char line[LINE_LENGTH];
    uint32_t before = m->mode;
    uint32_t answer = gui_mapping_set_mode(m, mode) ? before : 0;

    snprintf(line, sizeof(line), "Q119MAP|mode|f=%s|to=%u|r=%u|err=keep", name, (unsigned) mode,
             (unsigned) answer);
    expect_line(line);
    expect_state(name, m);
}

/* A Set or a Scale call's answer; Windows 95 leaves rubbish in the extents of one it refuses. */
static void expect_extents(const char *call, bool taken, GuiExtents old)
{
    char line[LINE_LENGTH];

    if (taken) {
        snprintf(line, sizeof(line), "%s|r=1|old=%d,%d|err=keep", call, (int) old.x, (int) old.y);
    } else {
        snprintf(line, sizeof(line), "%s|r=0|old=-652,99|err=keep", call);
    }
    expect_line(line);
}

static bool set_extents(GuiMapping *m, bool window, GuiExtents extents, GuiExtents *old_out)
{
    if (window) {
        *old_out = gui_mapping_set_window_extents(m, extents);
        return true;
    }

    return gui_mapping_set_viewport_extents(m, extents, old_out);
}

static void set(const char *name, GuiMapping *m, int32_t x, int32_t y)
{
    char call[LINE_LENGTH / 2];
    GuiExtents old = {0, 0};
    bool taken = set_extents(m, strcmp(name, "window") == 0, (GuiExtents) {x, y}, &old);

    snprintf(call, sizeof(call), "Q119MAP|ext|f=%s|to=%d,%d", name, (int) x, (int) y);
    expect_extents(call, taken, old);
    expect_state(name, m);
}

static void scale(const char *name, GuiMapping *m, GuiExtents x, GuiExtents y)
{
    char call[LINE_LENGTH / 2];
    GuiExtents old = {0, 0};
    bool window = strcmp(name, "window") == 0;
    GuiExtents scaled = {
        gui_mapping_scaled_extent(window ? m->x.window_extent : m->x.viewport_extent, x.x, x.y),
        gui_mapping_scaled_extent(window ? m->y.window_extent : m->y.viewport_extent, y.x, y.y),
    };
    bool taken = set_extents(m, window, scaled, &old);

    snprintf(call, sizeof(call), "Q119MAP|scale|f=%s|x=%d,%d|y=%d,%d", name, (int) x.x, (int) x.y,
             (int) y.x, (int) y.y);
    expect_extents(call, taken, old);
    expect_state(name, m);
}

static void point(const char *name, const GuiMapping *m, int32_t x, int32_t y)
{
    char line[LINE_LENGTH];

    snprintf(line, sizeof(line), "Q119MAP|pt|f=%s|p=%d,%d|r=1|dp=%d,%d|r2=1|lp=%d,%d|err=keep",
             name, (int) x, (int) y, (int) gui_axis_lp_to_dp(&m->x, x),
             (int) gui_axis_lp_to_dp(&m->y, y), (int) gui_axis_dp_to_lp(&m->x, x),
             (int) gui_axis_dp_to_lp(&m->y, y));
    expect_line(line);
}

/* Coordinates one after the other, eight to a line, to the device and then back. */
static void run(const char *name, const GuiMapping *m, int32_t first, int32_t count)
{
    for (int way = 0; way < 2; way++) {
        for (int32_t from = first; from < first + count; from += 8) {
            char line[LINE_LENGTH];
            int used = snprintf(line, sizeof(line), "Q119MAP|%s|n=%s|i=%d",
                                way == 0 ? "l2d" : "d2l", name, (int) from);

            for (int32_t at = 0; at < 8; at++) {
                int32_t value = from + at;
                int32_t x =
                    way == 0 ? gui_axis_lp_to_dp(&m->x, value) : gui_axis_dp_to_lp(&m->x, value);
                int32_t y =
                    way == 0 ? gui_axis_lp_to_dp(&m->y, value) : gui_axis_dp_to_lp(&m->y, value);

                used += snprintf(line + used, sizeof(line) - (size_t) used, "|%c=%d,%d",
                                 'a' + (char) at, (int) x, (int) y);
            }
            expect_line(line);
        }
    }
}

static void modes(GuiMapping *m)
{
    static const char *const names[] = {"zero",  "text",  "lometric",  "himetric",    "loenglish",
                                        "hieng", "twips", "isotropic", "anisotropic", "nine"};
    static const int32_t points[] = {1, 2, 10, 100, 254, 1000, -7, -1000, 32767, 32768, 100000};

    expect_state("new", m);
    for (uint32_t mode = 0; mode < 10; mode++) {
        set_mode(names[mode], m, mode);
        for (uint32_t index = 0; mode >= 1 && mode <= 8 && index < 11; index++) {
            point(names[mode], m, points[index], -points[index]);
        }
        set_mode("back", m, GUI_MM_TEXT);
    }
    for (uint32_t mode = 1; mode <= 7; mode++) {
        gui_mapping_set_mode(m, mode);
        set_mode(names[mode], m, GUI_MM_ANISOTROPIC);
        gui_mapping_set_mode(m, GUI_MM_TEXT);
    }

    GuiExtents old;

    gui_mapping_set_mode(m, GUI_MM_ANISOTROPIC);
    gui_mapping_set_window_extents(m, (GuiExtents) {300, 200});
    gui_mapping_set_viewport_extents(m, (GuiExtents) {30, -40}, &old);
    set_mode("same again", m, GUI_MM_ANISOTROPIC);
    set_mode("to isotropic", m, GUI_MM_ISOTROPIC);
    set_mode("to twips", m, GUI_MM_TWIPS);
    set_mode("and back", m, GUI_MM_ANISOTROPIC);
    set_mode("text", m, GUI_MM_TEXT);
}

static void extents(GuiMapping *m)
{
    static const uint32_t tried[] = {GUI_MM_TEXT, GUI_MM_LOMETRIC, GUI_MM_ISOTROPIC,
                                     GUI_MM_ANISOTROPIC};

    for (uint32_t index = 0; index < 4; index++) {
        GuiExtents old;

        gui_mapping_set_mode(m, tried[index]);
        set("window", m, 1000, 1000);
        set("view", m, 100, 50);
        set("view", m, 50, 100);
        set("view", m, 60, -60);
        set("window", m, 1000, 500);
        set("window", m, 500, -1000);
        set("window", m, 0, 100);
        set("window", m, 100, 0);
        set("view", m, 0, 0);
        set("view", m, 40000, 40000);
        set("window", m, 65536, 65537);
        gui_mapping_set_mode(m, GUI_MM_TEXT);
        gui_mapping_set_mode(m, tried[index]);
        gui_mapping_set_window_extents(m, (GuiExtents) {100, 100});
        gui_mapping_set_viewport_extents(m, (GuiExtents) {30, 20}, &old);
        scale("window", m, (GuiExtents) {3, 2}, (GuiExtents) {1, 3});
        scale("view", m, (GuiExtents) {2, 1}, (GuiExtents) {-3, 2});
        scale("window", m, (GuiExtents) {1, 1000}, (GuiExtents) {1, 1});
        scale("view", m, (GuiExtents) {1, 0}, (GuiExtents) {1, 1});
        gui_mapping_set_mode(m, GUI_MM_TEXT);
    }
}

typedef struct Tried
{
    const char *name;
    GuiMapping mapping;
} Tried;

/* clang-format off */
/* A mapping a line: its name, and each axis's window and viewport, origin and extent. */
static const Tried rounded[] = {
    {"third",  {GUI_MM_ANISOTROPIC, {0, 3, 0, 1},     {0, 3, 0, -1}}},
    {"half",   {GUI_MM_ANISOTROPIC, {0, 2, 0, 1},     {0, 2, 0, -1}}},
    {"more",   {GUI_MM_ANISOTROPIC, {0, 2, 0, 3},     {0, 2, 0, -3}}},
    {"flip",   {GUI_MM_ANISOTROPIC, {0, -4, 0, 3},    {0, 4, 0, 3}}},
    {"moved",  {GUI_MM_ANISOTROPIC, {1, 4, 0, 3},     {1, 4, 0, -3}}},
    {"placed", {GUI_MM_ANISOTROPIC, {0, 4, 5, 3},     {0, 4, 5, -3}}},
    {"icon",   {GUI_MM_ANISOTROPIC, {0, 1270, 0, 48}, {0, 1270, 48, -48}}},
    {"same",   {GUI_MM_ANISOTROPIC, {0, 7, 0, 7},     {0, 7, 0, 7}}},
};
static const Tried big =
    {"big",    {GUI_MM_ANISOTROPIC, {0, 30000, 0, 29999}, {0, 30000, 0, -29999}}};
static const Tried grow =
    {"grow",   {GUI_MM_ANISOTROPIC, {0, 1, 0, 1000},  {0, 1, 0, -1000}}};
static const Tried away =
    {"far",    {GUI_MM_ANISOTROPIC, {-30000, 1, 30000, 1}, {30000, 1, -30000, 1}}};
/* clang-format on */

static void rounding(void)
{
    static const int32_t large[] = {1269,   1270,  16935, 32766, -32768,
                                    -32769, 65535, 65536, 70000, INT32_MAX};

    for (uint32_t index = 0; index < sizeof(rounded) / sizeof(rounded[0]); index++) {
        run(rounded[index].name, &rounded[index].mapping, -8, 24);
        for (uint32_t at = 0; at < sizeof(large) / sizeof(large[0]); at++) {
            point(rounded[index].name, &rounded[index].mapping, large[at], large[at]);
        }
    }
    point("big", &big.mapping, 30000, -30000);
    point("big", &big.mapping, 32767, -32768);
    point("grow", &grow.mapping, 32, -32);
    point("grow", &grow.mapping, 33, -33);
    point("grow", &grow.mapping, 100, 3000);
    point("far", &away.mapping, 1, 1);
    point("far", &away.mapping, 30000, -30000);
}

static void moves(void)
{
    GuiMapping m = {GUI_MM_ANISOTROPIC, {1, 10, 3, 15}, {2, 10, 28, -15}};
    GuiMapping kept;

    expect_state("set", &m);
    m.x.window_origin += 4;
    m.y.window_origin += 5;
    expect_state("window by 4 5", &m);
    m.x.viewport_origin += 6;
    m.y.viewport_origin -= 7;
    expect_state("view by 6 -7", &m);
    run("moved", &m, 0, 8);
    kept = m;
    gui_mapping_set_mode(&m, GUI_MM_TEXT);
    expect_state("text", &m);
    expect_state("restored", &kept);
}

/* clang-format off */
/* The mappings Q119MTX draws in, in its order: each in pixels, a pixel and a half or less than one. */
static const Tried drawn[] = {
    {"plain", {GUI_MM_ANISOTROPIC, {0, 1, 0, 1},     {0, 1, 0, 1}}},
    {"up",    {GUI_MM_ANISOTROPIC, {0, 10, 1, 15},   {0, 10, 1, 15}}},
    {"down",  {GUI_MM_ANISOTROPIC, {0, 10, 1, 15},   {0, 10, 30, -15}}},
    {"small", {GUI_MM_ANISOTROPIC, {0, 100, 2, 9},   {0, 100, 29, -7}}},
    {"left",  {GUI_MM_ANISOTROPIC, {0, 10, 46, -15}, {0, 10, 1, 15}}},
};
/* clang-format on */
#define DRAWN_COUNT 5
#define UP 1
#define DOWN 2

/* The bitmap Q119MTX draws on. */
#define BOARD_WIDTH 48
#define BOARD_HEIGHT 32

/* Up to four numbers after "|key=" on a line; how many there are. */
static int numbers(const char *line, const char *key, int32_t out[4])
{
    char pattern[16];
    int value[4] = {0, 0, 0, 0};

    snprintf(pattern, sizeof(pattern), "|%s=", key);

    const char *found = strstr(line, pattern);
    int count = found == NULL ? 0
                              : sscanf(found + strlen(pattern), "%d,%d,%d,%d", &value[0], &value[1],
                                       &value[2], &value[3]);

    for (int index = 0; index < 4; index++) {
        out[index] = value[index];
    }

    return count;
}

/* A line's number after "|key=" held to what the kernel comes to. */
static void expect_number(const char *mapping, const char *line, const char *key, int32_t made)
{
    int32_t measured[4];
    char what[LINE_LENGTH];

    snprintf(what, sizeof(what), "Q119MTX %s %.24s %s", mapping, line + 8, key);
    host_expect(what, numbers(line, key, measured) >= 1);
    host_expect_u32(what, (uint32_t) made, (uint32_t) measured[0]);
}

/* A stock font has the same pixels in every mapping: those MM_TEXT's own lines give. */
typedef struct FontPixels
{
    int32_t down[4];
    int32_t across[2];
    int32_t text[4];
    int32_t letters[4];
} FontPixels;

static const char *const down_keys[4] = {"h", "asc", "desc", "il"};
static const char *const across_keys[2] = {"ave", "max"};

static void metrics_line(const Tried *tried, const char *line, FontPixels *font)
{
    int32_t value[4];

    for (int index = 0; index < 4; index++) {
        if (tried == &drawn[0] && numbers(line, down_keys[index], value) == 1) {
            font->down[index] = value[0];
        }
        expect_number(tried->name, line, down_keys[index],
                      gui_axis_logical_measure(&tried->mapping.y, font->down[index]));
    }
    for (int index = 0; index < 2; index++) {
        if (tried == &drawn[0] && numbers(line, across_keys[index], value) == 1) {
            font->across[index] = value[0];
        }
        expect_number(tried->name, line, across_keys[index],
                      gui_axis_logical_measure(&tried->mapping.x, font->across[index]));
    }
}

/* n is the text's two extents, w two characters' widths. */
static void extents_line(const Tried *tried, const char *line, FontPixels *font)
{
    int32_t text[4];
    int32_t letters[4];

    host_expect("a text's line is read",
                numbers(line, "n", text) == 2 && numbers(line, "w", letters) == 2);
    if (tried == &drawn[0]) {
        memcpy(font->text, text, sizeof(text));
        memcpy(font->letters, letters, sizeof(letters));
    }
    host_expect_u32("  how long the text is",
                    (uint32_t) gui_axis_logical_extent(&tried->mapping.x, font->text[0]),
                    (uint32_t) text[0]);
    host_expect_u32("  how high",
                    (uint32_t) gui_axis_logical_extent(&tried->mapping.y, font->text[1]),
                    (uint32_t) text[1]);
    for (int index = 0; index < 2; index++) {
        host_expect_u32(
            "  a letter's width",
            (uint32_t) gui_axis_logical_measure(&tried->mapping.x, font->letters[index]),
            (uint32_t) letters[index]);
    }
}

/*
 * A line drawn along x or along y: its box's narrow side is as wide as the
 * pen, by the x axis for both, unless the bitmap cuts it.
 */
static bool pen_line(const Tried *tried, const char *line, int32_t width)
{
    int32_t box[4];

    if (numbers(line, "box", box) != 4) {
        return false;
    }

    bool along_x = box[2] - box[0] > box[3] - box[1];
    int32_t pixels = gui_axis_device_length(&tried->mapping.x, width);

    if (along_x ? box[1] == 0 || box[3] == BOARD_HEIGHT : box[0] == 0 || box[2] == BOARD_WIDTH) {
        return false;
    }
    host_expect_u32("a pen's width", (uint32_t) (pixels > 1 ? pixels : 1),
                    (uint32_t) (along_x ? box[3] - box[1] : box[2] - box[0]));

    return true;
}

/* OffsetClipRgn's six pixels across and two down, given as so many of the mapping's units. */
static void moved_line(const Tried *tried, const char *line, const int32_t from[4])
{
    const GuiMapping *m = &tried->mapping;
    int32_t to[4];
    int32_t across = 6 * m->x.window_extent / abs(m->x.viewport_extent);
    int32_t down = 2 * m->y.window_extent / abs(m->y.viewport_extent);

    host_expect("the moved region's line is read", numbers(line, "dev", to) == 4);
    host_expect_u32("  as far across", (uint32_t) gui_axis_device_distance(&m->x, across),
                    (uint32_t) (to[0] - from[0]));
    host_expect_u32("  as far down", (uint32_t) gui_axis_device_distance(&m->y, down),
                    (uint32_t) (to[1] - from[1]));
}

static void test_sizes(void)
{
    static FontPixels fonts[2];
    static const char *const names[2] = {"|f=system|", "|f=ansivar|"};
    char line[LINE_LENGTH];
    int32_t region[4] = {0, 0, 0, 0};
    int32_t mapping = -1;
    uint32_t pens = 0;

    trace = fopen(SIZES_PATH, "rb");
    host_expect("Q119MTX's trace is read", trace != NULL);
    while (trace != NULL && fgets(line, sizeof(line), trace) != NULL) {
        const char *pen = strstr(line, "|ink|f=w");

        mapping += strstr(line, "|tm|f=system|") != NULL ? 1 : 0;
        if (mapping < 0 || mapping >= DRAWN_COUNT) {
            continue;
        }

        const Tried *tried = &drawn[mapping];

        for (int index = 0; index < 2; index++) {
            if (strstr(line, names[index]) == NULL) {
                continue;
            }
            if (strstr(line, "|tm|") != NULL) {
                metrics_line(tried, line, &fonts[index]);
            } else {
                extents_line(tried, line, &fonts[index]);
            }
        }
        if (pen != NULL) {
            pens += pen_line(tried, line, atoi(pen + 8)) ? 1U : 0U;
        }
        if (strstr(line, "|clip|f=less|") != NULL) {
            (void) numbers(line, "dev", region);
        }
        if (strstr(line, "|clip|f=moved|") != NULL) {
            moved_line(tried, line, region);
        }
    }
    if (trace != NULL) {
        fclose(trace);
    }
    host_expect_u32("in all five mappings", (uint32_t) (mapping + 1), DRAWN_COUNT);
    host_expect_u32("  with six pens, two lines each, four of them cut", pens, 56);
}

/*
 * An extent is what lies between its two ends, each put through the mapping by
 * itself: a unit of a pixel and a half takes two pixels here and one there.
 */
static void test_extents(void)
{
    const GuiAxis *across = &drawn[UP].mapping.x;
    const GuiAxis *down = &drawn[DOWN].mapping.y;

    host_expect("a unit from 0 on is two pixels", gui_axis_device_extent(across, 0, 1) == 2);
    host_expect("  from 1 on it is one", gui_axis_device_extent(across, 1, 1) == 1);
    host_expect("  three from 0 on are five", gui_axis_device_extent(across, 0, 3) == 5);
    host_expect("  and four from 1 on are six", gui_axis_device_extent(across, 1, 4) == 6);
    host_expect("  going back they are below 0", gui_axis_device_extent(across, 3, -3) == -5);
    host_expect("an axis that rises is not turned", !gui_axis_turned(across));
    host_expect("one that falls is", gui_axis_turned(down));
    host_expect("  its extents are below 0", gui_axis_device_extent(down, 0, 1) == -2 &&
                                                 gui_axis_device_extent(down, 1, 1) == -1);
    host_expect("  as its distances are", gui_axis_device_distance(down, 2) == -3);
    host_expect("  but its lengths are not", gui_axis_device_length(down, 2) == 3);
    host_expect("two extents below 0 turn nothing",
                !gui_axis_turned(&(GuiAxis) {0, -10, 0, -15}) &&
                    gui_axis_device_distance(&(GuiAxis) {0, -10, 0, -15}, 2) == 3);

    const GuiAxis *same = &rounded[7].mapping.x;

    host_expect("where nothing is scaled a size stays as it is",
                gui_axis_device_extent(same, 5, 100000) == 100000 &&
                    gui_axis_device_distance(same, -100000) == -100000 &&
                    gui_axis_device_length(same, 100000) == 100000 &&
                    gui_axis_logical_measure(same, 100000) == 100000 &&
                    gui_axis_logical_extent(same, 100000) == 100000);
}

/* Where nothing is scaled a drawing keeps the 32 bits a program gives, whatever LPtoDP answers. */
static void test_unscaled(void)
{
    GuiMapping m;

    gui_mapping_init(&m);
    m.x.window_origin = 4;
    m.x.viewport_origin = 100000;
    host_expect_u32("MM_TEXT moves by both origins", (uint32_t) gui_axis_to_device(&m.x, 100000),
                    199996);
    host_expect_u32("  and back", (uint32_t) gui_axis_to_logical(&m.x, 199996), 100000);
    host_expect("an axis of equal extents only moves", gui_axis_moves(&m.x));

    m = rounded[7].mapping;
    host_expect("  in another mode too", gui_axis_moves(&m.x));
    m = rounded[0].mapping;
    host_expect("one of two others scales", !gui_axis_moves(&m.x));
    host_expect_u32("  to the device as LPtoDP does", (uint32_t) gui_axis_to_device(&m.x, 100000),
                    (uint32_t) gui_axis_lp_to_dp(&m.x, 100000));
    host_expect_u32("  and back as DPtoLP does", (uint32_t) gui_axis_to_logical(&m.x, 7), 21);
}

static void test_isotropic_never_nothing(void)
{
    GuiMapping m;
    GuiExtents old;

    gui_mapping_init(&m);
    gui_mapping_set_mode(&m, GUI_MM_ISOTROPIC);
    gui_mapping_set_window_extents(&m, (GuiExtents) {30000, 1});
    host_expect("a window 30000 times as wide as high leaves a viewport one pixel high",
                m.x.viewport_extent == 96 && m.y.viewport_extent == 1);
    host_expect("  and turned round",
                gui_mapping_set_viewport_extents(&m, (GuiExtents) {-96, -96}, &old) &&
                    m.x.viewport_extent == -96 && m.y.viewport_extent == -1);
}

void test_gui_mapping(void)
{
    GuiMapping m;
    char line[LINE_LENGTH];

    trace = fopen(TRACE_PATH, "rb");
    host_expect("Q119MAP's trace is read", trace != NULL);
    if (trace != NULL) {
        /* The two lines about the machine. */
        host_expect("  past its head", fgets(line, sizeof(line), trace) != NULL &&
                                           fgets(line, sizeof(line), trace) != NULL);
        gui_mapping_init(&m);
        modes(&m);
        extents(&m);
        rounding();
        moves();
        fclose(trace);
    }

    test_sizes();
    test_extents();
    test_unscaled();
    test_isotropic_never_nothing();
}
