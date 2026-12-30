/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include "draw.h"
#include "gui_edge.h"
#include "gui_paint.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*
 * Every edge and frame control Q19DRAW drew on Windows 95 is drawn here and
 * compared with what the probe read back, pixel for pixel, straight from the
 * trace (w95tests/REF/OSR2/RESULTS/AUTO/Q19DRAW.TXT): the figure's name,
 * edge and flags, the answer, how far BF_ADJUST moved the rectangle, and
 * rows one pixel wider than the figure on every side over the desktop
 * colour.
 */

#define STRINGIFY_VALUE(x) #x
#define STRINGIFY(x) STRINGIFY_VALUE(x)
#define TRACE_PATH STRINGIFY(FOREVER95_W95T_RESULTS) "/Q19DRAW.TXT"
#define SCROLL_TRACE_PATH STRINGIFY(FOREVER95_W95T_RESULTS) "/Q23SCROL.TXT"

#define MAX_SIZE 20
#define DESKTOP GFX_RGB(0x00, 0x80, 0x80)

/*
 * Figures whose pixels this kernel does not draw: a type Windows 95 refused
 * (and still left a push frame behind, unexplained), and DFC_CAPTION, which
 * Windows 95 drew and answered TRUE for and this kernel refuses
 * (PROVISIONAL: nothing measured calls it).
 */
static const char *const undrawn[] = {"caption", "type9"};

static uint32_t pixels[MAX_SIZE * MAX_SIZE];
static GfxSurface surface;
static char *trace;

static bool load_trace(const char *path)
{
    FILE *file = fopen(path, "rb");

    if (file == NULL) {
        return false;
    }

    fseek(file, 0, SEEK_END);
    long size = ftell(file);
    fseek(file, 0, SEEK_SET);
    trace = malloc((size_t) size + 1);
    if (trace == NULL || fread(trace, 1, (size_t) size, file) != (size_t) size) {
        fclose(file);
        return false;
    }
    trace[size] = '\0';
    fclose(file);

    return true;
}

static char letter_of(GfxColor color)
{
    static const struct
    {
        GfxColor color;
        char letter;
    } letters[] = {
        {GFX_RGB(0x00, 0x00, 0x00), 'K'}, {GFX_RGB(0x80, 0x80, 0x80), 'G'},
        {GFX_RGB(0xC0, 0xC0, 0xC0), 'S'}, {GFX_RGB(0xFF, 0xFF, 0xFF), 'W'},
        {GFX_RGB(0x00, 0x80, 0x80), 'T'},
    };

    for (size_t index = 0; index < sizeof(letters) / sizeof(letters[0]); index++) {
        if (letters[index].color == color) {
            return letters[index].letter;
        }
    }

    return '?';
}

/* The value after "|key=" on a line, up to the next field. */
static long field(const char *line, const char *key, int base)
{
    char pattern[32];

    snprintf(pattern, sizeof(pattern), "|%s=", key);

    const char *found = strstr(line, pattern);
    const char *end = strchr(line, '\n');

    if (found == NULL || (end != NULL && found > end)) {
        return -1;
    }

    return strtol(found + strlen(pattern), NULL, base);
}

/* The figure's rows as the trace has them, joined; false if a row is missing. */
static bool rows_of(const char *probe, const char *name, int32_t height, int32_t width, char *rows)
{
    for (int32_t y = 0; y < height; y++) {
        char prefix[64];

        /* Q23SCROL's rows also say which column they start at, always 0 here. */
        snprintf(prefix, sizeof(prefix), "%s|px|f=%s|y=%d|%sr0=", probe, name, y,
                 strcmp(probe, "Q23SCROL") == 0 ? "x=0|" : "");

        const char *line = strstr(trace, prefix);

        if (line == NULL) {
            return false;
        }

        const char *cursor = line + strlen(prefix);
        int32_t x = 0;

        while (x < width && *cursor != '\n' && *cursor != '\0') {
            if (*cursor == '|') {
                cursor = strchr(cursor, '=') + 1;
                continue;
            }
            rows[y * width + x++] = *cursor++;
        }
        if (x != width) {
            return false;
        }
    }

    return true;
}

static bool is_undrawn(const char *name)
{
    for (size_t index = 0; index < sizeof(undrawn) / sizeof(undrawn[0]); index++) {
        if (strcmp(undrawn[index], name) == 0) {
            return true;
        }
    }

    return false;
}

/* The surface's pixels against the figure's rows in the trace. */
static void compare_figure(const char *probe, const char *name, int32_t width, int32_t height,
                           int32_t *checked)
{
    char expected[MAX_SIZE * MAX_SIZE];
    char label[96];

    snprintf(label, sizeof(label), "%s has its rows in the trace", name);
    host_expect(label, rows_of(probe, name, height, width, expected));

    bool same = true;

    for (int32_t y = 0; y < height; y++) {
        for (int32_t x = 0; x < width; x++) {
            char drawn = letter_of(gfx_surface_read(&surface, (uint32_t) x, (uint32_t) y));

            if (drawn != expected[y * width + x]) {
                if (same) {
                    printf("  %s: first difference at %d,%d: %c, Windows 95 %c\n", name, x, y,
                           drawn, expected[y * width + x]);
                }
                same = false;
            }
        }
    }

    snprintf(label, sizeof(label), "%s is drawn pixel for pixel as Windows 95 drew it", name);
    host_expect(label, same);
    (*checked)++;
}

/* Draw one figure (an edge or a frame control) and hold it to the trace. */
static void check_figure(const char *line, bool is_edge, int32_t *checked)
{
    char name[32];
    const char *start = strstr(line, "|f=") + 3;
    size_t length = strcspn(start, "|");

    snprintf(name, sizeof(name), "%.*s", (int) length, start);

    int32_t figure_width = is_edge ? 10 : 16;
    int32_t figure_height = is_edge ? 8 : 12;
    int32_t width = figure_width + 2;
    int32_t height = figure_height + 2;
    RECT rect = {1, 1, 1 + figure_width, 1 + figure_height};
    bool answer;
    char label[96];

    gfx_surface_init(&surface, pixels, (uint32_t) width, (uint32_t) height,
                     (uint32_t) width * GFX_BYTES_PER_PIXEL, gfx_format_xrgb8888());
    gfx_fill_rect(&surface, NULL, gfx_rect(0, 0, width, height), DESKTOP);
    if (is_edge) {
        answer = gui_edge_draw(&surface, NULL, &rect, (uint32_t) field(line, "edge", 16),
                               (uint32_t) field(line, "flags", 16));
    } else {
        answer = gui_edge_frame_control(&surface, NULL, &rect, (uint32_t) field(line, "type", 10),
                                        (uint32_t) field(line, "state", 16));
    }

    snprintf(label, sizeof(label), "%s answers as Windows 95 did", name);
    host_expect(label, (answer ? 1 : 0) == field(line, "r", 10) || strcmp(name, "caption") == 0);
    snprintf(label, sizeof(label), "%s moves the rectangle as Windows 95 did", name);
    host_expect(label, rect.left - 1 == field(line, "dl", 10) &&
                           rect.top - 1 == field(line, "dt", 10) &&
                           rect.right - 1 - figure_width == field(line, "dr", 10) &&
                           rect.bottom - 1 - figure_height == field(line, "db", 10));

    if (is_undrawn(name)) {
        return;
    }

    compare_figure("Q19DRAW", name, width, height, checked);
}

static void test_figures(void)
{
    int32_t edges = 0;
    int32_t frames = 0;

    for (const char *line = strstr(trace, "Q19DRAW|edge|"); line != NULL;
         line = strstr(line + 1, "Q19DRAW|edge|")) {
        check_figure(line, true, &edges);
    }
    for (const char *line = strstr(trace, "Q19DRAW|dfc|"); line != NULL;
         line = strstr(line + 1, "Q19DRAW|dfc|")) {
        check_figure(line, false, &frames);
    }

    host_expect("every edge figure of the trace was compared", edges == 55);
    host_expect("every drawn frame control of the trace was compared", frames == 10);
}

/*
 * Q23SCROL's DFC_SCROLL figures: 16 pixels square but the last, 17, each
 * with a ring of the desktop colour around it.
 */
static void test_scroll_figures(void)
{
    int32_t frames = 0;

    for (const char *line = strstr(trace, "Q23SCROL|dfc|"); line != NULL;
         line = strstr(line + 1, "Q23SCROL|dfc|")) {
        char name[32];
        const char *start = strstr(line, "|f=") + 3;
        size_t length = strcspn(start, "|");
        char label[96];

        snprintf(name, sizeof(name), "%.*s", (int) length, start);

        int32_t size = strcmp(name, "up.17") == 0 ? 17 : 16;
        RECT rect = {1, 1, 1 + size, 1 + size};

        gfx_surface_init(&surface, pixels, (uint32_t) size + 2, (uint32_t) size + 2,
                         ((uint32_t) size + 2) * GFX_BYTES_PER_PIXEL, gfx_format_xrgb8888());
        gfx_fill_rect(&surface, NULL, gfx_rect(0, 0, size + 2, size + 2), DESKTOP);

        bool answer = gui_edge_frame_control(&surface, NULL, &rect, GUI_DFC_SCROLL,
                                             (uint32_t) field(line, "state", 16));

        snprintf(label, sizeof(label), "%s answers as Windows 95 did", name);
        host_expect(label, (answer ? 1 : 0) == field(line, "r", 10));
        snprintf(label, sizeof(label), "%s leaves the rectangle", name);
        host_expect(label, rect.left == 1 && rect.top == 1 && rect.right == 1 + size &&
                               rect.bottom == 1 + size);
        compare_figure("Q23SCROL", name, size + 2, size + 2, &frames);
    }

    host_expect("every scroll frame control of the trace was compared", frames == 18);
}

/*
 * How many columns of black a scroll arrow pointing left takes inside its
 * edges, drawn in a cell @p width by @p height.
 */
static int32_t left_arrow_depth(int32_t width, int32_t height)
{
    RECT rect = {1, 1, 1 + width, 1 + height};
    int32_t depth = 0;

    gfx_surface_init(&surface, pixels, (uint32_t) width + 2, (uint32_t) height + 2,
                     ((uint32_t) width + 2) * GFX_BYTES_PER_PIXEL, gfx_format_xrgb8888());
    gfx_fill_rect(&surface, NULL, gfx_rect(0, 0, width + 2, height + 2), DESKTOP);
    (void) gui_edge_frame_control(&surface, NULL, &rect, GUI_DFC_SCROLL, GUI_DFCS_SCROLLLEFT);
    for (int32_t x = 3; x < width - 1; x++) {
        bool black = false;

        for (int32_t y = 3; y < height - 1; y++) {
            black = black || gfx_surface_read(&surface, (uint32_t) x, (uint32_t) y) ==
                                 gfx_surface_pack(&surface, GFX_RGB(0, 0, 0));
        }
        depth += black ? 1 : 0;
    }

    return depth;
}

/*
 * An arrow is as deep as its cell's square allows: four in Q23SCROL's 16
 * pixels, three in a 15 pixel bar's and two in a 10 pixel one's, the cell
 * longer than it is thick (Q32SBAR, v_20, h_30, h_t10).
 */
static void test_arrow_depths(void)
{
    host_expect("16 pixels square: four deep", left_arrow_depth(16, 16) == 4);
    host_expect("15 pixels: three deep", left_arrow_depth(15, 16) == 3);
    host_expect("10 pixels: two deep", left_arrow_depth(16, 10) == 2);
}

/*
 * Where an arrow lies across a cell thicker than it is long: as in a square of
 * 16 in the cell's middle, what is left over halved and rounded down. Windows
 * 95's bars 16 to 25 thick had their arrows from these rows, or columns, on.
 */
static void test_arrow_places(void)
{
    static const int32_t first[] = {4, 4, 5, 5, 6, 6, 7, 7, 8, 8};
    static const uint32_t kinds[] = {GUI_DFCS_SCROLLLEFT, GUI_DFCS_SCROLLRIGHT, GUI_DFCS_SCROLLUP,
                                     GUI_DFCS_SCROLLDOWN};
    uint32_t black;

    for (int32_t thick = 16; thick <= 25; thick++) {
        for (size_t kind = 0; kind < sizeof(kinds) / sizeof(kinds[0]); kind++) {
            bool sideways = kind < 2;
            int32_t width = sideways ? 16 : thick;
            int32_t height = sideways ? thick : 16;
            RECT rect = {0, 0, width, height};
            int32_t from = thick;
            int32_t to = -1;
            char label[64];

            gfx_surface_init(&surface, pixels, (uint32_t) width, (uint32_t) height,
                             (uint32_t) width * GFX_BYTES_PER_PIXEL, gfx_format_xrgb8888());
            (void) gui_edge_frame_control(&surface, NULL, &rect, GUI_DFC_SCROLL, kinds[kind]);
            black = gfx_surface_pack(&surface, GFX_RGB(0, 0, 0));
            for (int32_t y = 2; y < height - 2; y++) {
                for (int32_t x = 2; x < width - 2; x++) {
                    int32_t across = sideways ? y : x;

                    if (gfx_surface_read(&surface, (uint32_t) x, (uint32_t) y) == black) {
                        from = across < from ? across : from;
                        to = across > to ? across : to;
                    }
                }
            }
            snprintf(label, sizeof(label), "arrow %u across a cell of %d", (unsigned) kind,
                     (int) thick);
            host_expect(label, from == first[thick - 16] && to == first[thick - 16] + 6);
        }
    }
}

/* A clip keeps the edge inside it, as the window system's drawing relies on. */
static void test_clip(void)
{
    GfxRect clip = gfx_rect(0, 0, 6, 10);
    RECT rect = {1, 1, 11, 9};
    bool clean = true;

    gfx_surface_init(&surface, pixels, 12, 10, 12 * GFX_BYTES_PER_PIXEL, gfx_format_xrgb8888());
    gfx_fill_rect(&surface, NULL, gfx_rect(0, 0, 12, 10), DESKTOP);
    (void) gui_edge_draw(&surface, &clip, &rect, GUI_EDGE_RAISED, GUI_BF_RECT | GUI_BF_MIDDLE);
    for (uint32_t y = 0; y < 10; y++) {
        for (uint32_t x = 6; x < 12; x++) {
            clean = clean && gfx_surface_read(&surface, x, y) == DESKTOP;
        }
    }
    host_expect("nothing is drawn outside the clip", clean);
}

/*
 * In a DC of a pixel and a half to a unit each line of an edge goes through
 * the mapping by itself, two pixels wide or one, as Q119MDR's fills have them;
 * the rectangle is moved in the DC's units.
 */
static void test_scaled(void)
{
    static GuiDcs dcs;
    RECT rect = {0, 0, 6, 6};
    char across[10];
    char down[10];

    gui_dcs_init(&dcs);

    GuiDc *dc = gui_dc_create(&dcs, 1, 0x282, 0, 0, (RECT) {0, 0, 12, 12});

    dc->mapping.x = (GuiAxis) {0, 10, 0, 15};
    dc->mapping.y = (GuiAxis) {0, 10, 9, -15};
    gfx_surface_init(&surface, pixels, 12, 12, 12 * GFX_BYTES_PER_PIXEL, gfx_format_xrgb8888());
    gfx_fill_rect(&surface, NULL, gfx_rect(0, 0, 12, 12), DESKTOP);
    host_expect("an edge is drawn in a DC that scales",
                gui_edge_draw_at(&(GuiEdgePlace) {&surface, NULL, dc}, &rect,
                                 GUI_BDR_SUNKENOUTER | GUI_BDR_RAISEDINNER,
                                 GUI_BF_RECT | GUI_BF_ADJUST));
    for (uint32_t at = 0; at < 9; at++) {
        across[at] = letter_of(gfx_surface_read(&surface, at, 4));
        down[at] = letter_of(gfx_surface_read(&surface, 4, 8U - at));
    }
    across[9] = '\0';
    down[9] = '\0';
    host_expect_string("  its lines two pixels wide or one", across, "GGWTTTGGW");
    host_expect_string("  going up the screen where y does", down, "GGWTTTGGW");
    host_expect("  and the rectangle is moved in its units",
                rect.left == 2 && rect.top == 2 && rect.right == 4 && rect.bottom == 4);
}

/*
 * In a DC whose units are many to a pixel a checked button is a checkerboard
 * of pixels all the same; and a pushed one that its edges fill has nothing
 * inside them that would go over the edges.
 */
static void test_scaled_push(void)
{
    static GuiDcs dcs;
    RECT many = {0, 0, 318, 318};
    RECT few = {0, 0, 3, 3};
    bool checkered = true;

    gui_dcs_init(&dcs);

    GuiDc *dc = gui_dc_create(&dcs, 1, 0x282, 0, 0, (RECT) {0, 0, 12, 12});
    GuiEdgePlace place = {&surface, NULL, dc};

    dc->mapping.x = (GuiAxis) {0, 2540, 0, 96};
    dc->mapping.y = dc->mapping.x;
    gfx_surface_init(&surface, pixels, 12, 12, 12 * GFX_BYTES_PER_PIXEL, gfx_format_xrgb8888());
    gfx_fill_rect(&surface, NULL, gfx_rect(0, 0, 12, 12), DESKTOP);
    gui_edge_frame_control_at(&place, &many, GUI_DFC_BUTTON,
                              GUI_DFCS_BUTTONPUSH | GUI_DFCS_CHECKED);
    for (uint32_t at = 0; at < 144; at++) {
        GfxColor wanted = gui_system_color((at % 12 + at / 12) % 2 == 0 ? GUI_COLOR_BTNFACE
                                                                        : GUI_COLOR_BTNHIGHLIGHT);

        checkered = checkered && gfx_surface_read(&surface, at % 12, at / 12) == wanted;
    }
    host_expect("a checked button of 318 units is 12 pixels of checkerboard", checkered);

    dc->mapping.x = (GuiAxis) {0, 10, 0, 15};
    dc->mapping.y = dc->mapping.x;
    gui_edge_frame_control_at(&place, &few, GUI_DFC_BUTTON, GUI_DFCS_BUTTONPUSH | GUI_DFCS_PUSHED);
    host_expect("a pushed button of 3 units is its edges alone",
                gfx_surface_read(&surface, 2, 2) == gui_system_color(GUI_COLOR_3DLIGHT));
}

#define THUMB_TRACE_PATH STRINGIFY(FOREVER95_W95T_RESULTS) "/Q48CCA.TXT"
#define THUMB_WIDTH 11
#define THUMB_HEIGHT 23

/*
 * The pointed end of COMCTL32's trackbar thumb, 11 by 23 at the bottom of the
 * bar: two DrawEdge calls make the point (EDGE_RAISED, BF_SOFT |
 * BF_DIAGONAL_ENDTOPLEFT, then the same square five to the right with
 * BF_DIAGONAL_ENDBOTTOMLEFT), on the face colour: Q48CCA's rows 18 to 22 of
 * the thumb pixel for pixel; row 17 is the body's, drawn first.
 */
static void test_thumb_point(void)
{
    FILE *file = fopen(THUMB_TRACE_PATH, "rb");
    char line[160];
    uint32_t rows = 0;
    uint32_t wrong = 0;
    RECT left = {0, 17, 6, 23};
    RECT right = {5, 17, 11, 23};

    host_expect("Q48CCA's trace opens", file != NULL);
    if (file == NULL) {
        return;
    }

    gfx_surface_init(&surface, pixels, THUMB_WIDTH, THUMB_HEIGHT, THUMB_WIDTH * GFX_BYTES_PER_PIXEL,
                     gfx_format_xrgb8888());
    gfx_fill_rect(&surface, NULL, gfx_rect(0, 0, THUMB_WIDTH, THUMB_HEIGHT),
                  GFX_RGB(0xC0, 0xC0, 0xC0));
    gui_edge_draw(&surface, NULL, &left, GUI_EDGE_RAISED,
                  GUI_BF_SOFT | GUI_BF_DIAGONAL | GUI_BF_TOP | GUI_BF_LEFT);
    gui_edge_draw(&surface, NULL, &right, GUI_EDGE_RAISED,
                  GUI_BF_DIAGONAL | GUI_BF_BOTTOM | GUI_BF_LEFT);

    while (fgets(line, sizeof(line), file) != NULL) {
        unsigned y;
        char want[THUMB_WIDTH + 2];

        if (sscanf(line, "Q48CCA|px|f=thumb|y=%u|x=0|r0=%12s", &y, want) != 2 || y < 18 ||
            y >= THUMB_HEIGHT) {
            continue;
        }
        for (uint32_t x = 0; x < THUMB_WIDTH; x++) {
            GfxColor got = gfx_surface_read(&surface, x, y);
            char seen = got == GFX_RGB(0xDF, 0xDF, 0xDF) ? '0' : letter_of(got);

            wrong += seen != want[x] ? 1U : 0U;
        }
        rows++;
    }
    fclose(file);

    host_expect_u32("the point's five rows were read", rows, 5);
    host_expect_u32("its 55 pixels are Windows 95's", wrong, 0);
}

/*
 * An up-down control's upper button, 15 by 9 under the control's own frame:
 * DrawFrameControl's up arrow in it, two deep, starts 4 down (Q48CCA, ud:
 * its rows 2 to 10, the frame's column 15 left out).
 */
static void test_updown_arrow(void)
{
    FILE *file = fopen(THUMB_TRACE_PATH, "rb");
    char line[160];
    uint32_t rows = 0;
    uint32_t wrong = 0;
    RECT button = {0, 2, 15, 11};

    host_expect("Q48CCA's trace opens again", file != NULL);
    if (file == NULL) {
        return;
    }

    gfx_surface_init(&surface, pixels, 16, 11, 16 * GFX_BYTES_PER_PIXEL, gfx_format_xrgb8888());
    gfx_fill_rect(&surface, NULL, gfx_rect(0, 0, 16, 11), DESKTOP);
    (void) gui_edge_frame_control(&surface, NULL, &button, GUI_DFC_SCROLL, GUI_DFCS_SCROLLUP);

    while (fgets(line, sizeof(line), file) != NULL) {
        unsigned y;
        char want[20];

        if (sscanf(line, "Q48CCA|px|f=ud|y=%u|x=0|r0=%17s", &y, want) != 2 || y < 2 || y > 10) {
            continue;
        }
        for (uint32_t x = 0; x < 15; x++) {
            GfxColor got = gfx_surface_read(&surface, x, y);
            char seen = got == GFX_RGB(0xDF, 0xDF, 0xDF) ? '0' : letter_of(got);

            wrong += seen != want[x] ? 1U : 0U;
        }
        rows++;
    }
    fclose(file);

    host_expect_u32("the button's nine rows were read", rows, 9);
    host_expect_u32("its 135 pixels, arrow and edges, are Windows 95's", wrong, 0);
}

/*
 * A down arrow in a 15 by 9 button is the up arrow of the same button turned
 * over: Windows 95 drew GALLERY's up-downs' lower buttons with its two rows 3
 * and 4 down (shot G02), where Q48CCA's upper button has them 4 and 5 down.
 * The rows inside the frame, 2 to 6, are read across the button's middle
 * three columns, 6 to 8.
 */
static void test_down_arrow(void)
{
    static const char *const down[] = {"SSS", "KKK", "SKS", "SSS", "SSS"};
    static const char *const up[] = {"SSS", "SSS", "SKS", "KKK", "SSS"};
    RECT button = {0, 0, 15, 9};
    uint32_t wrong = 0;

    for (uint32_t pass = 0; pass < 2; pass++) {
        const char *const *want = pass == 0 ? down : up;

        gfx_surface_init(&surface, pixels, 16, 9, 16 * GFX_BYTES_PER_PIXEL, gfx_format_xrgb8888());
        gfx_fill_rect(&surface, NULL, gfx_rect(0, 0, 16, 9), DESKTOP);
        (void) gui_edge_frame_control(&surface, NULL, &button, GUI_DFC_SCROLL,
                                      pass == 0 ? GUI_DFCS_SCROLLDOWN : GUI_DFCS_SCROLLUP);
        for (uint32_t y = 2; y < 7; y++) {
            for (uint32_t x = 6; x < 9; x++) {
                wrong +=
                    letter_of(gfx_surface_read(&surface, x, y)) != want[y - 2][x - 6] ? 1U : 0U;
            }
        }
    }

    host_expect_u32("the arrows' rows in a 15 by 9 button", wrong, 0);
}

#define REACH_SIDE 48
#define REACH_AT 20
#define REACH_SIZE_MAX 14

static uint32_t reach_pixels[REACH_SIDE * REACH_SIDE];

/* The pixels a figure drew outside what gui_edge_reach says it can, cleared as they are counted. */
static uint32_t drawn_outside(RECT rect)
{
    RECT reach = gui_edge_reach(rect);
    uint32_t outside = 0;

    for (int32_t y = 0; y < REACH_SIDE; y++) {
        for (int32_t x = 0; x < REACH_SIDE; x++) {
            uint32_t *pixel = &reach_pixels[y * REACH_SIDE + x];
            bool within = x >= reach.left && x < reach.right && y >= reach.top && y < reach.bottom;

            outside += *pixel != DESKTOP && !within ? 1U : 0U;
            *pixel = DESKTOP;
        }
    }

    return outside;
}

/* Every edge and control, in rectangles of up to 14 pixels, empty ones and ones drawn backwards. */
static void test_reach(void)
{
    static const uint32_t types[] = {
        GUI_DFCS_BUTTONCHECK, GUI_DFCS_BUTTONRADIO,    GUI_DFCS_BUTTONPUSH,
        GUI_DFCS_SCROLLUP,    GUI_DFCS_SCROLLDOWN,     GUI_DFCS_SCROLLLEFT,
        GUI_DFCS_SCROLLRIGHT, GUI_DFCS_SCROLLCOMBOBOX, GUI_DFCS_SCROLLSIZEGRIP,
    };
    static const uint32_t states[] = {0,
                                      GUI_DFCS_PUSHED,
                                      GUI_DFCS_INACTIVE,
                                      GUI_DFCS_CHECKED,
                                      GUI_DFCS_PUSHED | GUI_DFCS_INACTIVE,
                                      GUI_DFCS_FLAT};
    uint32_t edges = 0;
    uint32_t controls = 0;

    gfx_surface_init(&surface, reach_pixels, REACH_SIDE, REACH_SIDE,
                     REACH_SIDE * GFX_BYTES_PER_PIXEL, gfx_format_xrgb8888());
    for (uint32_t index = 0; index < REACH_SIDE * REACH_SIDE; index++) {
        reach_pixels[index] = DESKTOP;
    }

    for (int32_t width = -REACH_SIZE_MAX; width <= REACH_SIZE_MAX; width++) {
        for (int32_t height = -REACH_SIZE_MAX; height <= REACH_SIZE_MAX; height++) {
            const RECT rect = {REACH_AT, REACH_AT, REACH_AT + width, REACH_AT + height};

            for (uint32_t flags = 0; flags <= (GUI_BF_RECT | GUI_BF_DIAGONAL); flags++) {
                RECT moved = rect;

                (void) gui_edge_draw(&surface, NULL, &moved, GUI_EDGE_RAISED,
                                     flags | GUI_BF_MIDDLE);
                edges += drawn_outside(rect);
            }
            for (size_t type = 0; type < sizeof(types) / sizeof(types[0]); type++) {
                for (size_t state = 0; state < sizeof(states) / sizeof(states[0]); state++) {
                    RECT button = rect;
                    RECT arrow = rect;

                    (void) gui_edge_frame_control(&surface, NULL, &button, GUI_DFC_BUTTON,
                                                  types[type] | states[state]);
                    (void) gui_edge_frame_control(&surface, NULL, &arrow, GUI_DFC_SCROLL,
                                                  types[type] | states[state]);
                    controls += drawn_outside(rect);
                }
            }
        }
    }
    host_expect_u32("pixels an edge draws past its reach", edges, 0);
    host_expect_u32("pixels a control draws past its reach", controls, 0);
}

void test_gui_edge(void)
{
    test_reach();
    test_scaled();
    test_scaled_push();

    host_expect("the Q19DRAW trace can be read", load_trace(TRACE_PATH));
    if (trace == NULL) {
        return;
    }

    test_figures();
    test_clip();
    test_arrow_depths();
    test_arrow_places();
    free(trace);
    trace = NULL;

    host_expect("the Q23SCROL trace can be read", load_trace(SCROLL_TRACE_PATH));
    if (trace == NULL) {
        return;
    }

    test_scroll_figures();
    free(trace);
    trace = NULL;

    test_thumb_point();
    test_updown_arrow();
    test_down_arrow();
}
