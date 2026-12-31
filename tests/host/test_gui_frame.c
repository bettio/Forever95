/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gui_frame.h"
#include "gui_paint.h"
#include "icon.h"

/*
 * A window's frame as Q15NCWIN measured it on Windows 95: every point of its
 * hit-test grids, and every pixel it read back of the frames' corners and
 * caption buttons, straight from the trace in
 * w95tests/REF/OSR2/RESULTS/AUTO/Q15NCWIN.TXT. Nothing is copied out of it
 * by hand.
 */

#define STRINGIFY_VALUE(x) #x
#define STRINGIFY(x) STRINGIFY_VALUE(x)
#define TRACE_PATH STRINGIFY(FOREVER95_W95T_RESULTS) "/Q15NCWIN.TXT"

#define WIDTH 640
#define HEIGHT 480
#define SENTINEL 0x00A5A5A5U
#define LINE_SIZE 160

#define WS_OVERLAPPEDWINDOW 0x00CF0000U
#define WS_DIALOG_CAPTION 0x00C80000U

static uint32_t storage[WIDTH * HEIGHT];
static GfxSurface surface;

typedef struct Probed
{
    const char *name;
    const char *title;
    uint32_t style;
    RECT window;
} Probed;

static const Probed probed[] = {
    {"a", "Q15A", WS_OVERLAPPEDWINDOW, {40, 40, 360, 280}},
    {"d", "Q15D", WS_DIALOG_CAPTION, {380, 40, 600, 190}},
    {"max", "Q15A", WS_OVERLAPPEDWINDOW | WS_MAXIMIZE, {-4, -4, 644, 484}},
};

#define PROBED_COUNT (sizeof(probed) / sizeof(probed[0]))

static const Probed *probed_named(const char *name)
{
    for (uint32_t index = 0; index < PROBED_COUNT; index++) {
        if (strcmp(probed[index].name, name) == 0) {
            return &probed[index];
        }
    }

    return NULL;
}

/* The value after "|key=" in a trace line, up to the next '|', in @p out. */
static bool field(const char *line, const char *key, char *out, size_t size)
{
    char pattern[16];
    const char *start;
    size_t length = 0;

    snprintf(pattern, sizeof(pattern), "|%s=", key);
    start = strstr(line, pattern);
    if (start == NULL) {
        return false;
    }
    start += strlen(pattern);
    while (start[length] != '\0' && start[length] != '|' && start[length] != '\n' &&
           length + 1 < size) {
        length++;
    }
    memcpy(out, start, length);
    out[length] = '\0';

    return true;
}

/* A row of characters split over r0, r1 and r2. */
static void row_of(const char *line, char *out, size_t size)
{
    static const char *const keys[] = {"r0", "r1", "r2"};

    out[0] = '\0';
    for (uint32_t index = 0; index < 3; index++) {
        char part[32];

        if (field(line, keys[index], part, sizeof(part))) {
            strncat(out, part, size - strlen(out) - 1);
        }
    }
}

/* The grid's offsets along one side, as the probe visits them. */
static int32_t grid_offset(int32_t index, int32_t size)
{
    if (index < 32) {
        return index - 1;
    }
    if (index == 32) {
        return size / 2;
    }

    return size - (65 - index) + 1;
}

static char hit_char(uint32_t hit)
{
    static const char codes[] = "ET0cCSgmhvnxlrtabudeBOXH";
    int32_t index = (int32_t) hit + 2;

    if (index < 0 || index >= (int32_t) (sizeof(codes) - 1)) {
        return '?';
    }

    return codes[index];
}

static void check_grid_row(const char *line, uint32_t *points, uint32_t *wrong)
{
    char name[8];
    char y_text[8];
    char row[80];
    const Probed *window;

    if (!field(line, "w", name, sizeof(name)) || !field(line, "y", y_text, sizeof(y_text))) {
        return;
    }
    window = probed_named(name);
    if (window == NULL) {
        return;
    }

    RECT client = gui_frame_client(window->style, 0, window->window);
    int32_t y = atoi(y_text);
    int32_t width = window->window.right - window->window.left;

    row_of(line, row, sizeof(row));
    for (int32_t column = 0; column < (int32_t) strlen(row); column++) {
        int32_t x = grid_offset(column, width);
        uint32_t hit = gui_frame_hit_test(window->style, 0, window->window, client,
                                          window->window.left + x, window->window.top + y);

        (*points)++;
        if (hit_char(hit) != row[column]) {
            if (*wrong < 5) {
                printf("    %s at %d,%d: %c, Windows 95 %c\n", name, x, y, hit_char(hit),
                       row[column]);
            }
            (*wrong)++;
        }
    }
}

static GfxColor colour_of(char code, bool *known)
{
    *known = true;
    switch (code) {
    case 'K':
        return GFX_RGB(0x00, 0x00, 0x00);
    case 'N':
        return GFX_RGB(0x00, 0x00, 0x80);
    case 'G':
        return GFX_RGB(0x80, 0x80, 0x80);
    case 'S':
        return GFX_RGB(0xC0, 0xC0, 0xC0);
    case 'W':
        return GFX_RGB(0xFF, 0xFF, 0xFF);
    case 'T':
        return GFX_RGB(0x00, 0x80, 0x80);
    case 'r':
        return GFX_RGB(0xFF, 0x00, 0x00);
    case 'l':
        return GFX_RGB(0x00, 0xFF, 0x00);
    case 'b':
        return GFX_RGB(0x00, 0x00, 0xFF);
    case 'y':
        return GFX_RGB(0xFF, 0xFF, 0x00);
    default:
        *known = false;
        return 0;
    }
}

/* A window with no icon shows the system's logo, as USER32 gives it (user32_caption_icon). */
static const GfxIconImage *caption_icon(void)
{
    return gfx_icon_system(GfxIconWinLogo, 16);
}

static void paint(const Probed *probe, bool active)
{
    GuiWindow window;
    GuiRegion whole;

    for (uint32_t index = 0; index < WIDTH * HEIGHT; index++) {
        storage[index] = SENTINEL;
    }
    gfx_surface_init(&surface, storage, WIDTH, HEIGHT, WIDTH * GFX_BYTES_PER_PIXEL,
                     gfx_format_xrgb8888());

    memset(&window, 0, sizeof(window));
    window.style = probe->style;
    window.window = probe->window;
    window.client = gui_frame_client(window.style, window.ex_style, window.window);
    gui_region_init(&whole, window.window);
    gui_paint_frame(&surface, &window, probe->title, active,
                    gui_frame_has_icon(window.style, 0) ? caption_icon() : NULL,
                    (window.style & WS_THICKFRAME) != 0, 0, &whole);
}

/*
 * The frame's pixels outside the client, the title's included. The system
 * menu's icon is Forever95's own, so its box is left out.
 */
static void check_pixel_row(const Probed *probe, const char *line, uint32_t *pixels,
                            uint32_t *wrong)
{
    char x_text[8];
    char y_text[8];
    char row[80];

    if (!field(line, "x", x_text, sizeof(x_text)) || !field(line, "y", y_text, sizeof(y_text))) {
        return;
    }

    RECT client = gui_frame_client(probe->style, 0, probe->window);
    int32_t left = atoi(x_text);
    int32_t y = atoi(y_text);

    row_of(line, row, sizeof(row));
    for (int32_t column = 0; column < (int32_t) strlen(row); column++) {
        int32_t x = left + column;
        int32_t screen_x = probe->window.left + x;
        int32_t screen_y = probe->window.top + y;
        bool known;
        GfxColor expected = colour_of(row[column], &known);
        bool in_client = screen_x >= client.left && screen_x < client.right &&
                         screen_y >= client.top && screen_y < client.bottom;
        int32_t frame = gui_frame_width(probe->style, 0);
        bool in_icon = x >= frame + 2 && x < frame + 18 && y >= frame + 2 && y < frame + 16;

        if (!known || in_client || in_icon) {
            continue;
        }

        GfxColor actual = gfx_surface_read(&surface, (uint32_t) screen_x, (uint32_t) screen_y);

        (*pixels)++;
        if (actual != expected) {
            if (*wrong < 5) {
                printf("    %s at %d,%d: %06X, Windows 95 %06X\n", probe->name, x, y, actual,
                       expected);
            }
            (*wrong)++;
        }
    }
}

/*
 * The probe read each window's frame twice: a first inactive and d active,
 * then a active and d inactive; the maximized window once, active.
 */
static void test_trace(const char *trace)
{
    char line[LINE_SIZE];
    const char *cursor = trace;
    uint32_t points = 0;
    uint32_t wrong_hits = 0;
    uint32_t pixels = 0;
    uint32_t wrong_pixels = 0;
    uint32_t pixel_blocks = 0;
    const Probed *painting = NULL;

    while (*cursor != '\0') {
        size_t length = strcspn(cursor, "\n");

        if (length >= sizeof(line)) {
            length = sizeof(line) - 1;
        }
        memcpy(line, cursor, length);
        line[length] = '\0';
        cursor += length + (cursor[length] == '\n' ? 1 : 0);

        if (strncmp(line, "Q15NCWIN|ht|", 12) == 0) {
            check_grid_row(line, &points, &wrong_hits);
        } else if (strncmp(line, "Q15NCWIN|pixels|", 16) == 0) {
            char name[8];

            if (field(line, "w", name, sizeof(name))) {
                painting = probed_named(name);
                /* Blocks 0 and 3 are inactive: a first, d second. */
                paint(painting, pixel_blocks != 0 && pixel_blocks != 3);
                pixel_blocks++;
            }
        } else if (strncmp(line, "Q15NCWIN|px|w=max|", 18) == 0) {
            if (painting != probed_named("max")) {
                painting = probed_named("max");
                paint(painting, true);
            }
            check_pixel_row(painting, line, &pixels, &wrong_pixels);
        } else if (strncmp(line, "Q15NCWIN|px|", 12) == 0 && painting != NULL) {
            check_pixel_row(painting, line, &pixels, &wrong_pixels);
        }
    }

    host_expect_u32("hit-test points in the trace", points > 3 * 65 * 60 ? 1 : 0, 1);
    host_expect_u32("hit-test points unlike Windows 95's", wrong_hits, 0);
    host_expect_u32("frame pixels compared", pixels > 5000 ? 1 : 0, 1);
    host_expect_u32("frame pixels unlike Windows 95's", wrong_pixels, 0);
}

static char *load_trace(void)
{
    FILE *file = fopen(TRACE_PATH, "rb");
    char *text;
    long size;

    if (file == NULL) {
        return NULL;
    }
    fseek(file, 0, SEEK_END);
    size = ftell(file);
    fseek(file, 0, SEEK_SET);
    text = malloc((size_t) size + 1);
    if (text != NULL && fread(text, 1, (size_t) size, file) != (size_t) size) {
        free(text);
        text = NULL;
    }
    if (text != NULL) {
        text[size] = '\0';
    }
    fclose(file);

    return text;
}

/* A caption with no system menu has no buttons and is caption all along. */
static void test_no_system_menu(void)
{
    RECT window = {0, 0, 200, 100};
    uint32_t style = WS_CAPTION | WS_THICKFRAME;
    RECT client = gui_frame_client(style, 0, window);
    GuiCaptionButtons buttons = gui_frame_caption_buttons(style, 0, window);

    host_expect("no close box without a system menu", gui_rect_is_empty(buttons.close));
    host_expect_u32("its caption's right end",
                    gui_frame_hit_test(style, 0, window, client, 190, 10), HTCAPTION);
    host_expect_u32("its caption's left end", gui_frame_hit_test(style, 0, window, client, 8, 10),
                    HTCAPTION);
}

/*
 * A dialog frame's caption has no icon, as a message box's (Q21MBOX), and
 * its left end is caption; the close box stays. Without the modal frame the
 * icon is there and hit as the system menu.
 */
static void test_modal_frame(void)
{
    RECT window = {0, 0, 200, 100};
    uint32_t style = WS_CAPTION | WS_SYSMENU;
    RECT client = gui_frame_client(style, 0, window);

    host_expect("a modal frame's caption has no icon",
                !gui_frame_has_icon(style, WS_EX_DLGMODALFRAME));
    host_expect("any other caption with a system menu has one", gui_frame_has_icon(style, 0));
    host_expect("no system menu, no icon", !gui_frame_has_icon(WS_CAPTION, 0));
    host_expect_u32("a modal frame's caption's left end",
                    gui_frame_hit_test(style, WS_EX_DLGMODALFRAME, window, client, 8, 10),
                    HTCAPTION);
    host_expect_u32("its close box",
                    gui_frame_hit_test(style, WS_EX_DLGMODALFRAME, window, client, 190, 10),
                    HTCLOSE);
    host_expect_u32("the icon of a caption with one",
                    gui_frame_hit_test(style, 0, window, client, 8, 10), HTSYSMENU);
}

/*
 * WS_EX_CONTEXTHELP's "?" button sits where a maximize button would, two
 * pixels left of the close box, and is hit across the zone there (Notepad's
 * Find box, run 3's N08); a caption with minimize and maximize buttons, or
 * without the style, has none.
 */
static void test_context_help(void)
{
    RECT window = {0, 0, 200, 100};
    uint32_t style = WS_CAPTION | WS_SYSMENU;
    uint32_t ex_style = WS_EX_DLGMODALFRAME | WS_EX_CONTEXTHELP;
    RECT client = gui_frame_client(style, ex_style, window);
    GuiCaptionButtons buttons = gui_frame_caption_buttons(style, ex_style, window);

    host_expect_u32("the ? button ends two pixels left of the close box",
                    (uint32_t) buttons.help.right, (uint32_t) (buttons.close.left - 2));
    host_expect_u32("it is a button's width", (uint32_t) (buttons.help.right - buttons.help.left),
                    16);
    host_expect_u32("level with the close box", (uint32_t) buttons.help.top,
                    (uint32_t) buttons.close.top);
    host_expect_u32("it is hit as HTHELP",
                    gui_frame_hit_test(style, ex_style, window, client, buttons.help.left + 4, 10),
                    HTHELP);
    host_expect_u32("the close box beside it stays HTCLOSE",
                    gui_frame_hit_test(style, ex_style, window, client, buttons.close.left + 4, 10),
                    HTCLOSE);
    host_expect_u32("left of its zone the caption",
                    gui_frame_hit_test(style, ex_style, window, client, buttons.help.left - 8, 10),
                    HTCAPTION);
    host_expect("none with minimize and maximize buttons",
                gui_rect_is_empty(gui_frame_caption_buttons(style | WS_MINIMIZEBOX | WS_MAXIMIZEBOX,
                                                            ex_style, window)
                                      .help));
    host_expect(
        "none without the style",
        gui_rect_is_empty(gui_frame_caption_buttons(style, WS_EX_DLGMODALFRAME, window).help));
}

/*
 * A static edge is one pixel outside a border and a client edge, a sunken line
 * all round (Q39ODRAW kinds: SS_SUNKEN's ink reaches all of 50x30).
 */
static void test_static_edge(void)
{
    RECT window = {10, 20, 60, 50};
    RECT client = gui_frame_client_ex(WS_CHILD, WS_EX_STATICEDGE, window);
    RECT both = gui_frame_client_ex(WS_CHILD, WS_EX_STATICEDGE | WS_EX_CLIENTEDGE, window);
    RECT bordered = gui_frame_client_ex(WS_CHILD | WS_BORDER, WS_EX_STATICEDGE, window);

    host_expect("a static edge takes a pixel all round",
                client.left == 11 && client.top == 21 && client.right == 59 && client.bottom == 49);
    host_expect("a client edge goes inside it",
                both.left == 13 && both.top == 23 && both.right == 57 && both.bottom == 47);
    host_expect("a border goes outside it", bordered.left == 12 && bordered.top == 22 &&
                                                bordered.right == 58 && bordered.bottom == 48);
}

/*
 * The frame of a few pairs of styles; gui.frame_styles has them all, against
 * the rule that Windows 95's answers for 952 windows gave.
 */
static void test_styles_together(void)
{
    host_expect("a dialog's extended style makes a dialog's frame of a border",
                gui_frame_width(WS_BORDER, WS_EX_DLGMODALFRAME) == 3);
    host_expect("and of nothing", gui_frame_width(0, WS_EX_DLGMODALFRAME) == 3);
    host_expect("a sizing frame with no border is a pixel thinner",
                gui_frame_width(WS_THICKFRAME, 0) == 3);
    host_expect("a static edge takes the raised one's place",
                gui_frame_width(WS_CAPTION, WS_EX_STATICEDGE) == 2);
    host_expect("but not a dialog's",
                gui_frame_width(WS_CAPTION, WS_EX_STATICEDGE | WS_EX_DLGMODALFRAME) == 3);
    host_expect_u32("the raised edge comes with a dialog's extended style",
                    gui_frame_ex_style(WS_POPUP | WS_BORDER, WS_EX_DLGMODALFRAME),
                    WS_EX_DLGMODALFRAME | WS_EX_WINDOWEDGE);
    host_expect_u32("and goes where nothing brings it",
                    gui_frame_ex_style(WS_POPUP | WS_BORDER, WS_EX_WINDOWEDGE), 0);
    host_expect_u32("as beside a static edge",
                    gui_frame_ex_style(WS_POPUP | WS_CAPTION, WS_EX_WINDOWEDGE | WS_EX_STATICEDGE),
                    WS_EX_STATICEDGE);
}

/*
 * Maximized, a window fills the work area with its frame just outside it:
 * the screen (Q15NCWIN's 648x488 at -4,-4), or what a 28-pixel taskbar
 * leaves (648x460, ADR-185). The track limits stay the screen's.
 */
static void test_minmax_work_area(void)
{
    RECT screen = {0, 0, WIDTH, HEIGHT};
    RECT above_bar = {0, 0, WIDTH, 452};
    RECT inset = {100, 50, 600, 400};
    MINMAXINFO whole = gui_frame_minmax(WS_OVERLAPPEDWINDOW, 0, screen);
    MINMAXINFO bar = gui_frame_minmax(WS_OVERLAPPEDWINDOW, 0, above_bar);
    MINMAXINFO icon = gui_frame_minmax(WS_OVERLAPPEDWINDOW | WS_MINIMIZE, 0, screen);
    MINMAXINFO dialog = gui_frame_minmax(WS_DIALOG_CAPTION, 0, inset);

    host_expect("the screen: 648x488 at -4,-4",
                whole.ptMaxSize.x == 648 && whole.ptMaxSize.y == 488 &&
                    whole.ptMaxPosition.x == -4 && whole.ptMaxPosition.y == -4);
    host_expect("above a taskbar: 648x460 at -4,-4",
                bar.ptMaxSize.x == 648 && bar.ptMaxSize.y == 460 && bar.ptMaxPosition.x == -4 &&
                    bar.ptMaxPosition.y == -4);
    host_expect("a dialog frame in an inset area: 506x356 at 97,47",
                dialog.ptMaxSize.x == 506 && dialog.ptMaxSize.y == 356 &&
                    dialog.ptMaxPosition.x == 97 && dialog.ptMaxPosition.y == 47);
    host_expect("an icon opened maximized is as large as any window with its frame",
                icon.ptMaxSize.x == 648 && icon.ptMaxSize.y == 488 && icon.ptMaxPosition.x == -4 &&
                    icon.ptMaxPosition.y == -4);
    host_expect("the track limits are the screen's",
                bar.ptMaxTrackSize.x == whole.ptMaxTrackSize.x &&
                    bar.ptMaxTrackSize.y == whole.ptMaxTrackSize.y &&
                    bar.ptMinTrackSize.x == whole.ptMinTrackSize.x);
}

void test_gui_frame(void)
{
    char *trace = load_trace();

    host_expect("the Q15NCWIN trace can be read", trace != NULL);
    if (trace != NULL) {
        test_trace(trace);
        free(trace);
    }
    test_no_system_menu();
    test_modal_frame();
    test_context_help();
    test_static_edge();
    test_styles_together();
    test_minmax_work_area();
}
