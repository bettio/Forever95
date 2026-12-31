/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <stdio.h>
#include <string.h>

#include "font.h"
#include "gui_dc.h"
#include "gui_font.h"
#include "gui_frame.h"
#include "gui_menu.h"
#include "gui_paint.h"
#include "gui_region.h"
#include "icon.h"

#define STRINGIFY_VALUE(x) #x
#define STRINGIFY(x) STRINGIFY_VALUE(x)
#define THIRD_STATE_TRACE STRINGIFY(FOREVER95_W95T_RESULTS) "/Q45PIX.TXT"

#define WIDTH 640
#define HEIGHT 480
#define SENTINEL 0x00A5A5A5U

#define WS_OVERLAPPEDWINDOW 0x00CF0000U
#define WS_OVERLAPPED_CAPTION 0x00C00000U
#define WS_SYSMENU 0x00080000U
#define WS_MINIMIZEBOX 0x00020000U

#define LIGHT GFX_RGB(0xC0, 0xC0, 0xC0)
#define LIGHT_3D GFX_RGB(0xDF, 0xDF, 0xDF)
#define WHITE GFX_RGB(0xFF, 0xFF, 0xFF)
#define SHADOW GFX_RGB(0x80, 0x80, 0x80)
#define BLACK GFX_RGB(0x00, 0x00, 0x00)
#define NAVY GFX_RGB(0x00, 0x00, 0x80)
#define RIBBON_INK GFX_RGB(0x17, 0x19, 0x1C)
#define TEAL GFX_RGB(0x00, 0x80, 0x80)

static uint32_t storage[WIDTH * HEIGHT];
static GfxSurface surface;

static GfxFace spleen(void)
{
    return gfx_face_plain(gfx_font_system());
}

/* A strike of the table by face and height, or Spleen when the table has none. */
static GfxFace face_named(const char *name, uint8_t height)
{
    for (uint32_t index = 0; index < gfx_font_count(); index++) {
        const GfxFont *font = gfx_font_at(index);

        if (strcmp(font->face, name) == 0 && font->height == height) {
            return gfx_face_plain(font);
        }
    }

    return spleen();
}

static void reset(void)
{
    for (uint32_t index = 0; index < WIDTH * HEIGHT; index++) {
        storage[index] = SENTINEL;
    }
    gfx_surface_init(&surface, storage, WIDTH, HEIGHT, WIDTH * GFX_BYTES_PER_PIXEL,
                     gfx_format_xrgb8888());
}

static GuiWindow u02_window(void)
{
    GuiWindow window;
    RECT placed = {40, 40, 360, 280};

    memset(&window, 0, sizeof(window));
    window.style = WS_OVERLAPPEDWINDOW;
    window.window = placed;
    window.client = gui_frame_client(window.style, window.ex_style, placed);

    return window;
}

static void expect_pixel(const char *what, int32_t x, int32_t y, GfxColor expected)
{
    char message[160];
    GfxColor actual = gfx_surface_read(&surface, (uint32_t) x, (uint32_t) y);

    snprintf(message, sizeof(message), "%s at %d,%d is %06X, not %06X", what, x, y, actual,
             expected);
    host_expect(message, actual == expected);
}

/* A window with no icon shows the system's logo, as USER32 gives it (user32_caption_icon). */
static const GfxIconImage *caption_icon(void)
{
    return gfx_icon_system(GfxIconWinLogo, 16);
}

/*
 * The frame of U02PAINT's window at 40,40, pixel for pixel where Q06METR
 * sampled Windows 95's: two raised edges and button face, an 18-pixel navy
 * caption, a face-coloured line, then the client.
 */
static void test_frame_pixels(void)
{
    GuiWindow window = u02_window();

    GuiRegion whole;

    reset();
    gui_region_init(&whole, window.window);
    gui_paint_frame(&surface, &window, "", true, caption_icon(),
                    (window.style & WS_THICKFRAME) != 0, 0, &whole);

    expect_pixel("the outer top edge", 300, 40, LIGHT_3D);
    expect_pixel("the inner top edge", 300, 41, WHITE);
    expect_pixel("the frame's face", 300, 42, LIGHT);
    expect_pixel("the frame's face", 300, 43, LIGHT);
    for (int32_t y = 44; y < 62; y++) {
        expect_pixel("the active caption", 300, y, NAVY);
    }
    expect_pixel("the line under the caption", 300, 62, LIGHT);
    expect_pixel("the client is not the frame's", 300, 63, SENTINEL);

    expect_pixel("the outer left edge", 40, 100, LIGHT_3D);
    expect_pixel("the inner left edge", 41, 100, WHITE);
    expect_pixel("the left face", 43, 100, LIGHT);
    expect_pixel("the client's first column is not the frame's", 44, 100, SENTINEL);

    expect_pixel("the outer right edge", 359, 100, BLACK);
    expect_pixel("the inner right edge", 358, 100, SHADOW);
    expect_pixel("the right face", 356, 100, LIGHT);
    expect_pixel("the client's last column is not the frame's", 355, 100, SENTINEL);

    expect_pixel("the outer bottom edge", 200, 279, BLACK);
    expect_pixel("the inner bottom edge", 200, 278, SHADOW);
    expect_pixel("the client's last row is not the frame's", 200, 275, SENTINEL);

    expect_pixel("nothing outside the window", 39, 39, SENTINEL);
    expect_pixel("nothing outside the window", 360, 280, SENTINEL);
}

/*
 * A frame with a menu bar and a client edge, as 16-bit Solitaire makes it:
 * the edge goes around what is below the bar, its top lines on the bar's
 * next two rows and its right side starting there, as Windows 95 drew it
 * (the w16-games run); the bar's own rows are USER32's, not the frame's.
 */
static void test_frame_menu_edge(void)
{
    GuiWindow window = u02_window();
    GuiRegion whole;

    window.ex_style = WS_EX_CLIENTEDGE;
    reset();
    gui_region_init(&whole, window.window);
    gui_paint_frame(&surface, &window, "", true, caption_icon(), false, 19, &whole);

    expect_pixel("the bar's last row is not the frame's", 200, 81, SENTINEL);
    expect_pixel("the bar's right end is not the edge's", 355, 81, SENTINEL);
    expect_pixel("the bar's left end is not the edge's", 44, 81, SENTINEL);
    expect_pixel("the edge's outer top line, below the bar", 200, 82, SHADOW);
    expect_pixel("the edge's inner top line", 200, 83, BLACK);
    expect_pixel("the outer right line starts on the outer top line's row", 355, 82, WHITE);
    expect_pixel("the inner right line starts on the inner top line's row", 354, 83, LIGHT_3D);
    expect_pixel("the outer top line reaches the inner right line's column", 354, 82, SHADOW);
    expect_pixel("the outer left line", 44, 100, SHADOW);
    expect_pixel("the inner left line", 45, 100, BLACK);
    expect_pixel("the client is not the frame's", 200, 84, SENTINEL);
}

static void test_caption(void)
{
    GuiWindow window = u02_window();
    uint32_t inked = 0;
    GuiRegion whole;

    reset();
    gui_region_init(&whole, window.window);
    gui_paint_frame(&surface, &window, "U02PAINT", false, caption_icon(),
                    (window.style & WS_THICKFRAME) != 0, 0, &whole);
    expect_pixel("an inactive caption is grey", 300, 50, SHADOW);

    gui_paint_caption(&surface, &window, "U02PAINT", true, caption_icon(), &whole);
    expect_pixel("activation repaints it navy", 300, 50, NAVY);

#if !FOREVER95_WIN95_ICONS
    /* The ribbon's lowest ink, which a local build replaces with Windows 95's logo. */
    expect_pixel("the system menu's icon, before the title", 56, 57, RIBBON_INK);
#endif
    expect_pixel("the caption around the icon", 45, 45, NAVY);
    for (int32_t y = 44; y < 62; y++) {
        for (int32_t x = 62; x < 62 + 8 * 6; x++) {
            inked += gfx_surface_read(&surface, (uint32_t) x, (uint32_t) y) == WHITE ? 1U : 0U;
        }
    }
    host_expect("the title is written in white where Windows 95 put it", inked > 40);
    /* The title starts 20 pixels into the caption and 2 down; U inks from its second column. */
    expect_pixel("the title's U, 20 pixels in and 2 down", 65, 48, WHITE);
    expect_pixel("nothing of it before", 64, 48, NAVY);
    expect_pixel("nothing of it above", 65, 47, NAVY);

    /* A modal frame's, which has none. */
    window.ex_style = WS_EX_DLGMODALFRAME;
    gui_paint_caption(&surface, &window, "U02PAINT", true, NULL, &whole);
    expect_pixel("a caption with no icon", 56, 57, NAVY);
    expect_pixel("its title's U, 2 pixels in", 47, 48, WHITE);
}

/*
 * Minesweeper's caption at 40,40, 154 wide, with no sizing frame: the title
 * stops 19 + 36 pixels short of the caption's end, at 136, and "Minesweeper"
 * would end at 138, so Windows 95 wrote "Mineswee..." (run 4's shot M01): its
 * dots on the baseline at 120, 124 and 128, and nothing of the title after.
 */
static void test_caption_ellipsis(void)
{
    GuiWindow window;
    RECT placed = {40, 40, 194, 275};
    GuiRegion whole;
    uint32_t past = 0;
    uint32_t dots = 0;

    memset(&window, 0, sizeof(window));
    window.style = WS_OVERLAPPED_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    window.window = placed;
    window.client = gui_frame_client(window.style, window.ex_style, placed);

    reset();
    gui_region_init(&whole, window.window);
    gui_paint_caption(&surface, &window, "Minesweeper", true, caption_icon(), &whole);
    for (int32_t y = 44; y < 62; y++) {
        for (int32_t x = 130; x < 139; x++) {
            past += gfx_surface_read(&surface, (uint32_t) x, (uint32_t) y) == WHITE ? 1U : 0U;
        }
    }
    host_expect("nothing of the title past its dots", past == 0);
    for (int32_t x = 120; x < 130; x++) {
        dots += gfx_surface_read(&surface, (uint32_t) x, 55) == WHITE ? 1U : 0U;
    }
    host_expect("three bold dots on the baseline", dots == 6);
    for (int32_t x = 120; x < 130; x++) {
        dots -= gfx_surface_read(&surface, (uint32_t) x, 54) == WHITE ? 1U : 0U;
    }
    host_expect("and nothing above them", dots == 6);
}

/*
 * A caption 60 wide, with room for the dots alone: Windows 95 keeps the first
 * letter, here the "s" of "shaped" from 24 pixels in, and what the dots after it
 * have no room for is cut, the whole of the third (Q113RGNF).
 */
static void test_caption_first_letter(void)
{
    GuiWindow window;
    RECT placed = {40, 40, 100, 80};
    GuiRegion whole;
    uint32_t letter = 0;
    uint32_t baseline = 0;

    memset(&window, 0, sizeof(window));
    window.style = WS_OVERLAPPED_CAPTION | WS_SYSMENU;
    window.window = placed;
    window.client = gui_frame_client(window.style, window.ex_style, placed);

    reset();
    gui_region_init(&whole, window.window);
    gui_paint_caption(&surface, &window, "shaped", true, caption_icon(), &whole);
    for (int32_t x = 64; x < 69; x++) {
        letter += gfx_surface_read(&surface, (uint32_t) x, 51) == WHITE ? 1U : 0U;
    }
    host_expect("a narrow caption keeps its title's first letter", letter == 4);
    for (int32_t x = 64; x < 79; x++) {
        baseline += gfx_surface_read(&surface, (uint32_t) x, 55) == WHITE ? 1U : 0U;
    }
    host_expect("with the two dots there is room for", baseline == 7);
    expect_pixel("the second one's end", 75, 55, WHITE);
}

/* How many pixels of @p color lie inside a caption button, its edges left out. */
static uint32_t inside_button(RECT button, GfxColor color)
{
    uint32_t count = 0;

    for (int32_t y = button.top + 2; y < button.bottom - 2; y++) {
        for (int32_t x = button.left + 2; x < button.right - 2; x++) {
            count += gfx_surface_read(&surface, (uint32_t) x, (uint32_t) y) == color ? 1U : 0U;
        }
    }

    return count;
}

/*
 * CALC's caption: a minimize box but no maximize box in its style. Windows
 * 95 still shows both buttons, the maximize glyph embossed, in the shadow
 * colour over a highlight copy (run 3's and run 4's shots C01 to C15).
 */
static void test_caption_disabled_button(void)
{
    GuiWindow window;
    RECT placed = {40, 40, 300, 300};
    GuiRegion whole;

    memset(&window, 0, sizeof(window));
    window.style = WS_OVERLAPPED_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    window.window = placed;
    window.client = gui_frame_client(window.style, window.ex_style, placed);

    GuiCaptionButtons buttons =
        gui_frame_caption_buttons(window.style, window.ex_style, window.window);
    RECT minimize = gui_rect_offset(buttons.minimize, placed.left, placed.top);
    RECT maximize = gui_rect_offset(buttons.maximize, placed.left, placed.top);

    reset();
    gui_region_init(&whole, window.window);
    gui_paint_caption(&surface, &window, "Calculator", true, caption_icon(), &whole);
    host_expect("the minimize glyph is black", inside_button(minimize, BLACK) > 0);
    host_expect("the maximize glyph has no black", inside_button(maximize, BLACK) == 0);
    host_expect("the maximize glyph is in the shadow colour", inside_button(maximize, SHADOW) > 0);
    host_expect("over a highlight copy", inside_button(maximize, WHITE) > 0);
}

/*
 * WS_EX_CONTEXTHELP's "?" button, as Notepad's Find box shows it (run 3's
 * N08): a caption button with the question mark's 22 black pixels, its top
 * five in from the button's left and two down.
 */
static void test_caption_help_button(void)
{
    GuiWindow window;
    RECT placed = {40, 40, 300, 200};
    GuiRegion whole;

    memset(&window, 0, sizeof(window));
    window.style = WS_OVERLAPPED_CAPTION | WS_SYSMENU;
    window.ex_style = WS_EX_DLGMODALFRAME | WS_EX_CONTEXTHELP;
    window.window = placed;
    window.client = gui_frame_client(window.style, window.ex_style, placed);

    GuiCaptionButtons buttons =
        gui_frame_caption_buttons(window.style, window.ex_style, window.window);
    RECT help = gui_rect_offset(buttons.help, placed.left, placed.top);

    reset();
    gui_region_init(&whole, window.window);
    gui_paint_caption(&surface, &window, "Find", true, NULL, &whole);
    host_expect_u32("the question mark's pixels", inside_button(help, BLACK), 22);
    expect_pixel("its top row starts six in", help.left + 6, help.top + 2, BLACK);
    expect_pixel("not five", help.left + 5, help.top + 2, LIGHT);
    expect_pixel("its dot", help.left + 7, help.top + 10, BLACK);
}

/*
 * A close box grayed with its system menu's Close, as a message box with OK
 * alone shows it (run 11's Q97U1): embossed as a maximize button the style
 * does not ask for is.
 */
static void test_caption_grayed_close(void)
{
    GuiWindow window;
    RECT placed = {40, 40, 300, 200};
    GuiRegion whole;

    memset(&window, 0, sizeof(window));
    window.style = WS_OVERLAPPED_CAPTION | WS_SYSMENU;
    window.ex_style = WS_EX_DLGMODALFRAME;
    window.window = placed;
    window.client = gui_frame_client(window.style, window.ex_style, placed);
    window.close_grayed = true;

    GuiCaptionButtons buttons =
        gui_frame_caption_buttons(window.style, window.ex_style, window.window);
    RECT close = gui_rect_offset(buttons.close, placed.left, placed.top);

    reset();
    gui_region_init(&whole, window.window);
    gui_paint_caption(&surface, &window, "Box", true, NULL, &whole);
    host_expect("the grayed cross has no black", inside_button(close, BLACK) == 0);
    host_expect("it is in the shadow colour", inside_button(close, SHADOW) > 0);
    host_expect("over a highlight copy", inside_button(close, WHITE) > 0);
}

/*
 * A disabled check box and radio button: the inside in the button face's
 * colour and the mark in the shadow's (Solitaire's Keep score and CALC's
 * Dec, run 4's shots L07 and C15).
 */
static void test_check_mark_disabled(void)
{
    GuiRegion whole;

    reset();
    gui_region_init(&whole, (RECT) {0, 0, WIDTH, HEIGHT});
    gui_paint_check_mark(&surface, &whole, 100, 100, false, 1, false, false);
    expect_pixel("an enabled box is white inside", 102, 102, WHITE);
    expect_pixel("with a black mark", 109, 103, BLACK);
    gui_paint_check_mark(&surface, &whole, 100, 100, false, 1, false, true);
    expect_pixel("a disabled box is the face's colour inside", 102, 102, LIGHT);
    expect_pixel("with a shadow mark", 109, 103, SHADOW);
    gui_paint_check_mark(&surface, &whole, 100, 120, true, 1, false, true);
    expect_pixel("a disabled radio button likewise", 106, 125, SHADOW);
    expect_pixel("round its dot", 104, 125, LIGHT);
}

/* While it is held, a box's inside is the face's colour and its mark stays (Q61OBM's picture). */
static void test_check_mark_held(void)
{
    GuiRegion whole;

    reset();
    gui_region_init(&whole, (RECT) {0, 0, WIDTH, HEIGHT});
    gui_paint_check_mark(&surface, &whole, 100, 100, false, 1, true, false);
    expect_pixel("a held box is the face's colour inside", 102, 102, LIGHT);
    expect_pixel("with its black mark", 109, 103, BLACK);
    gui_paint_check_mark(&surface, &whole, 100, 120, true, 1, true, false);
    expect_pixel("a held radio button keeps its dot", 106, 125, BLACK);
    expect_pixel("the face's colour round it", 104, 125, LIGHT);
    gui_paint_check_mark(&surface, &whole, 100, 140, false, 2, true, false);
    expect_pixel("a held third state has no pattern", 102, 142, LIGHT);
    expect_pixel("but its shadow mark", 109, 143, SHADOW);
}

/*
 * A three-state box in its third state, held to what Q45PIX read back on
 * Windows 95: its control was 20 pixels high, so the box started on row 3.
 */
static void test_check_mark_third_state(void)
{
    static const struct
    {
        char letter;
        GfxColor color;
    } legend[] = {{'S', LIGHT}, {'G', SHADOW}, {'K', BLACK}, {'W', WHITE}, {'0', LIGHT_3D}};
    FILE *trace = fopen(THIRD_STATE_TRACE, "rb");
    char line[256];
    GuiRegion whole;
    int32_t rows = 0;

    host_expect("the third state has its trace", trace != NULL);
    if (trace == NULL) {
        return;
    }
    reset();
    gui_region_init(&whole, (RECT) {0, 0, WIDTH, HEIGHT});
    gui_paint_check_mark(&surface, &whole, 100, 103, false, 2, false, false);
    while (fgets(line, sizeof(line), trace) != NULL) {
        int y;
        char row[17];

        if (sscanf(line, "Q45PIX|px|f=check3|y=%d|x=0|r0=%16s", &y, row) != 2 || y < 3 || y > 15) {
            continue;
        }
        rows++;
        for (int32_t x = 0; x < 13; x++) {
            for (size_t index = 0; index < sizeof(legend) / sizeof(legend[0]); index++) {
                if (legend[index].letter == row[x]) {
                    expect_pixel("the third state is Windows 95's", 100 + x, 100 + y,
                                 legend[index].color);
                }
            }
        }
    }
    fclose(trace);
    host_expect_u32("the third state's rows", (uint32_t) rows, 13);

    gui_paint_check_mark(&surface, &whole, 100, 100, false, 2, false, true);
    expect_pixel("disabled, its inside is the face's alone", 102, 102, LIGHT);
    expect_pixel("disabled, its mark is the shadow's still", 109, 103, SHADOW);
}

/* The memory the menus live in, which the kernel takes from frames at boot. */
static void init_menus(GuiMenus *pool)
{
    static ObjectPoolSlot slots[GUI_MENU_CAPACITY];
    static GuiMenu storage[GUI_MENU_CAPACITY];
    static GuiMenuItem items[GUI_MENU_ITEM_POOL];
    GuiMenuStore store = {slots, storage, items};

    gui_menus_init(pool, store);
}

/*
 * The console window's system menu as K03 shows it: the standard items,
 * Close without its accelerator, then Edit, which opens a submenu, a
 * checked Toolbar, a separator and Properties, in a popup 95 by 177 at
 * 44,62. Edit's arrow is K03's sixteen pixels, and nothing beside them.
 */
static void test_menu_submenu_arrow(void)
{
    static GuiMenus menus;
    GuiRegion whole;
    GfxFace face = gui_font_interface_face(GuiFontMenu);
    int32_t width;
    int32_t height;

    init_menus(&menus);
    uint32_t outer = gui_menu_system_create(&menus, 1, false);
    uint32_t system = gui_menu_submenu(&menus, outer, 0);
    uint32_t edit = gui_menu_new(&menus, 1);

    gui_menu_insert(&menus, edit, GUI_MENU_NO_POSITION, GUI_MF_GRAYED, 0xE002, 0, "Mar&k", 0);
    gui_menu_insert(&menus, edit, GUI_MENU_NO_POSITION, GUI_MF_GRAYED, 0xE000, 0, "Cop&y\tEnter",
                    0);
    gui_menu_insert(&menus, edit, GUI_MENU_NO_POSITION, GUI_MF_GRAYED, 0xE001, 0, "&Paste", 0);
    gui_menu_insert(&menus, edit, GUI_MENU_NO_POSITION, GUI_MF_GRAYED, 0xE004, 0, "Scro&ll", 0);
    GuiMenuPlace close;

    host_expect("the system menu has Close",
                gui_menu_locate(&menus, system, 0xF060, false, &close));
    gui_menu_modify(&menus, close, GUI_MF_DEFAULT, 0xF060, 0, "&Close", 0);
    gui_menu_insert(&menus, system, GUI_MENU_NO_POSITION, GUI_MF_POPUP, 0, edit, "&Edit", 0);
    gui_menu_insert(&menus, system, GUI_MENU_NO_POSITION, GUI_MF_CHECKED, 0xE00E, 0, "&Toolbar", 0);
    gui_menu_insert(&menus, system, GUI_MENU_NO_POSITION, GUI_MF_SEPARATOR, 0, 0, NULL, 0);
    gui_menu_insert(&menus, system, GUI_MENU_NO_POSITION, 0, 0xE005, 0, "&Properties", 0);

    const GuiMenu *menu = gui_menu_find(&menus, system);

    char size[80];

    gui_menu_popup_size(menu, &face, &width, &height);
    snprintf(size, sizeof(size), "the popup, %dx%d, is K03's 95x177", width, height);
    host_expect(size, width == 95 && height == 177);

    RECT popup = {44, 62, 44 + width, 62 + height};
    RECT edit_item = gui_menu_popup_item(menu, popup, 7);

    char row[96];

    snprintf(row, sizeof(row), "Edit's row, %d,%d,%d,%d, is K03's 47,176,136,193",
             (int) edit_item.left, (int) edit_item.top, (int) edit_item.right,
             (int) edit_item.bottom);
    host_expect(row, edit_item.left == 47 && edit_item.top == 176 && edit_item.right == 136 &&
                         edit_item.bottom == 193);

    reset();
    gui_region_init(&whole, (RECT) {0, 0, WIDTH, HEIGHT});
    gui_paint_menu_popup(&surface, &whole, popup, menu, GUI_MENU_NO_POSITION);
    for (int32_t column = 0; column < 4; column++) {
        for (int32_t y = 178; y <= 188; y++) {
            bool drawn = y >= 180 + column && y <= 186 - column;
            char what[64];

            snprintf(what, sizeof(what), "the arrow's column %d", column);
            expect_pixel(what, 126 + column, y, drawn ? BLACK : LIGHT);
        }
    }
    expect_pixel("nothing before the arrow", 125, 183, LIGHT);
    expect_pixel("nothing after it", 130, 183, LIGHT);
}

/* A bar 20 by 19 whose one item shows @p picture, drawn alone on the surface. */
static void draw_picture(GuiMenus *menus, uint32_t picture, bool pressed)
{
    GuiMenuItem item;
    GuiRegion whole;
    RECT bar = {100, 100, 120, 119};
    uint32_t handle = gui_menu_new(menus, 1);

    memset(&item, 0, sizeof(item));
    item.flags = GUI_MF_BITMAP;
    item.bitmap = picture;
    host_expect("the bar takes a picture", gui_menu_put(menus, handle, 0, &item));

    reset();
    gui_region_init(&whole, (RECT) {0, 0, WIDTH, HEIGHT});
    gui_paint_menu_bar(&surface, &whole, bar, gui_menu_find(menus, handle),
                       pressed ? 0 : GUI_MENU_NO_POSITION, false, NULL);
    (void) gui_menu_destroy(menus, handle);
}

/*
 * The buttons a frame's bar shows for its maximized child: one pressed is
 * drawn sunken, and a grayed one, which no press sinks, has its glyph
 * embossed. Minimize and Close have a grayed picture each.
 */
static void test_bar_pictures(void)
{
    static GuiMenus menus;
    static uint32_t up[WIDTH * HEIGHT];
    static const uint32_t plain[] = {GUI_MENU_PICTURE_MINIMIZE, GUI_MENU_PICTURE_CLOSE};
    static const uint32_t grayed[] = {GUI_MENU_PICTURE_MINIMIZE_GRAYED,
                                      GUI_MENU_PICTURE_CLOSE_GRAYED};

    init_menus(&menus);
    for (size_t index = 0; index < 2; index++) {
        draw_picture(&menus, plain[index], false);
        memcpy(up, storage, sizeof(up));
        draw_picture(&menus, plain[index], true);
        host_expect("a button pressed is drawn so", memcmp(up, storage, sizeof(up)) != 0);

        draw_picture(&menus, grayed[index], false);
        host_expect("a grayed one is drawn otherwise", memcmp(up, storage, sizeof(up)) != 0);
        memcpy(up, storage, sizeof(up));
        draw_picture(&menus, grayed[index], true);
        host_expect("and a press does not sink it", memcmp(up, storage, sizeof(up)) == 0);
    }
}

/*
 * A window under another is drawn only where it shows: not a pixel of the
 * frame, the caption, a fill or the text lands under the window above.
 */
static void test_covered(void)
{
    GuiWindow window = u02_window();
    RECT above = {200, 50, 400, 300};
    GuiRegion visible;
    GfxColor paper = WHITE;
    uint32_t leaked = 0;

    reset();
    gui_region_init(&visible, window.window);
    gui_region_subtract(&visible, above);
    gui_paint_frame(&surface, &window, "U02PAINT U02PAINT U02PAINT", true, caption_icon(),
                    (window.style & WS_THICKFRAME) != 0, 0, &visible);
    gui_paint_fill(&surface, &visible, window.client, WHITE);
    GfxFace face = spleen();

    gui_paint_text(&surface, &visible, 150, 100, &face, "text under the window above", 27, BLACK,
                   &paper);

    for (int32_t y = above.top; y < above.bottom && y < HEIGHT; y++) {
        for (int32_t x = above.left; x < above.right && x < WIDTH; x++) {
            leaked += gfx_surface_read(&surface, (uint32_t) x, (uint32_t) y) != SENTINEL ? 1U : 0U;
        }
    }

    host_expect_u32("nothing drawn under the window above", leaked, 0);
    expect_pixel("the caption shows left of it", 100, 45, NAVY);
    expect_pixel("the client shows left of it", 100, 200, WHITE);
    expect_pixel("the frame shows below it", 300, 40, LIGHT_3D);
}

static void test_desktop_and_brushes(void)
{
    RECT screen = {0, 0, WIDTH, HEIGHT};
    GuiRegion area;
    GfxColor color;

    reset();
    gui_region_init(&area, screen);
    gui_paint_desktop(&surface, &area, NULL, screen);
    expect_pixel("the desktop is teal", 0, 0, TEAL);
    expect_pixel("everywhere", WIDTH - 1, HEIGHT - 1, TEAL);

    /* A 3x2 picture, red but for a blue top left, tiled then centred (ADR-254). */
    static uint32_t picture_pixels[6] = {0x0000FF, 0xFF0000, 0xFF0000,
                                         0xFF0000, 0xFF0000, 0xFF0000};
    GfxSurface picture;
    GuiWallpaper tiled = {&picture, true, false, {0}};
    RECT part = {4, 3, 20, 9};

    gfx_surface_init(&picture, picture_pixels, 3, 2, 12, gfx_format_xrgb8888());
    reset();
    gui_region_init(&area, part);
    gui_paint_desktop(&surface, &area, &tiled, screen);
    expect_pixel("a tile's corner falls on a multiple of its size", 6, 4, 0x0000FF);
    expect_pixel("the next tile's too", 9, 6, 0x0000FF);
    expect_pixel("and the rest of each tile is the picture's", 7, 4, 0xFF0000);
    expect_pixel("nothing outside the area", 3, 4, SENTINEL);

    GuiWallpaper centred = {&picture, false, false, {0}};

    reset();
    gui_region_init(&area, screen);
    gui_paint_desktop(&surface, &area, &centred, screen);
    expect_pixel("centred, the picture's top left is in the middle", (WIDTH - 3) / 2,
                 (HEIGHT - 2) / 2, 0x0000FF);
    expect_pixel("and the colour around it", 0, 0, TEAL);

    RECT wider = {0, 0, WIDTH * 2, HEIGHT * 2};

    reset();
    gui_paint_desktop(&surface, &area, &centred, wider);
    expect_pixel("laid on a larger screen, it is centred in that one", WIDTH - 2, HEIGHT - 1,
                 0x0000FF);
    expect_pixel("not in the surface", (WIDTH - 3) / 2, (HEIGHT - 2) / 2, TEAL);

    /* A pattern (ADR-406): set bits black, the first at the left, from the screen's top left. */
    GuiWallpaper patterned = {NULL, false, true, {0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03}};

    reset();
    gui_paint_desktop(&surface, &area, &patterned, screen);
    expect_pixel("a set bit is black", 0, 0, 0x000000);
    expect_pixel("a clear one the desktop's colour", 1, 0, TEAL);
    expect_pixel("every eighth column and row again", 16, 8, 0x000000);
    expect_pixel("the last row's last two bits", 7, 7, 0x000000);
    expect_pixel("their neighbour clear", 5, 7, TEAL);
    patterned.picture = &picture;
    reset();
    gui_paint_desktop(&surface, &area, &patterned, screen);
    expect_pixel("a picture over the pattern", (WIDTH - 3) / 2, (HEIGHT - 2) / 2, 0x0000FF);
    expect_pixel("the pattern around it", 0, 0, 0x000000);

    RECT offset = {3, 2, WIDTH, HEIGHT};

    patterned.picture = NULL;
    reset();
    gui_paint_desktop(&surface, &area, &patterned, offset);
    expect_pixel("laid elsewhere, it starts there", 3, 2, 0x000000);
    expect_pixel("not at the surface's corner", 0, 0, TEAL);

    host_expect("COLOR_WINDOW + 1 is white", gui_brush_color(6, &color) && color == WHITE);
    host_expect("COLOR_BTNFACE + 1 is grey", gui_brush_color(16, &color) && color == LIGHT);
    host_expect("0 is no brush", !gui_brush_color(0, &color));
    host_expect("nor is a handle past the system colours", !gui_brush_color(26, &color));
    host_expect("INFOBK comes back in RGB", gui_system_color(24) == GFX_RGB(0xFF, 0xFF, 0xE1));

    gui_system_color_set(15, GFX_RGB(1, 2, 3));
    gui_system_color_set(GUI_SYSTEM_COLORS, GFX_RGB(4, 5, 6));
    host_expect("a colour set is the brush's too",
                gui_brush_color(16, &color) && color == GFX_RGB(1, 2, 3));
    host_expect("its neighbours stay",
                gui_system_color(14) == WHITE && gui_system_color(24) == GFX_RGB(0xFF, 0xFF, 0xE1));
    host_expect("nothing is past the table", gui_system_color(GUI_SYSTEM_COLORS) == 0);
    gui_system_colors_reset();
    host_expect("and Windows 95's come back", gui_system_color(15) == LIGHT);
}

static void test_rects(void)
{
    RECT a = {10, 10, 60, 40};
    RECT b = {40, 20, 100, 70};
    RECT empty = {5, 5, 5, 9};
    RECT merged = gui_rect_union(a, b);
    RECT common = gui_rect_intersect(a, b);
    RECT apart = gui_rect_intersect(a, (RECT) {70, 70, 80, 80});

    host_expect("two invalidations merge to their bounding box (Q03PAINT)",
                merged.left == 10 && merged.top == 10 && merged.right == 100 &&
                    merged.bottom == 70);
    host_expect("the intersection",
                common.left == 40 && common.top == 20 && common.right == 60 && common.bottom == 40);
    host_expect("rectangles apart meet nowhere", gui_rect_is_empty(apart));
    host_expect("an empty rectangle adds nothing",
                gui_rect_union(empty, a).left == 10 && gui_rect_union(a, empty).right == 60);
}

static void test_dcs(void)
{
    static GuiDcs dcs;
    RECT clip = {44, 63, 356, 276};

    gui_dcs_init(&dcs);

    GuiDc *dc = gui_dc_create(&dcs, 3, 0x282, 44, 63, clip);

    host_expect("a DC", dc != NULL);
    host_expect("tagged apart from an HWND and a KERNEL32 handle",
                (dc->hdc & 3U) == 1U && dc->hdc >= 0x401U);
    host_expect("black text on white, opaque (Q06METR)", dc->text_color == BLACK &&
                                                             dc->background_color == WHITE &&
                                                             dc->background_mode == GUI_BK_OPAQUE);

    uint32_t stale = dc->hdc;

    host_expect("found", gui_dc_find(&dcs, stale) == dc);
    host_expect("an HWND is no DC", gui_dc_find(&dcs, 0x282) == NULL);
    host_expect("given back", gui_dc_free(&dcs, stale) && gui_dc_find(&dcs, stale) == NULL);

    gui_dc_create(&dcs, 3, 0x282, 0, 0, clip);
    gui_dc_create(&dcs, 4, 0x286, 0, 0, clip);
    host_expect_u32("a process's DCs go with it", gui_dc_release_owner(&dcs, 3), 1);
    host_expect_u32("and only its", gui_dc_live(&dcs), 1);
}

/* A push button's edges and face, raised, pushed and focused. */
static void test_button(void)
{
    RECT rect = {100, 100, 240, 132};
    GuiRegion visible;

    reset();
    gui_region_init(&visible, rect);
    gui_paint_button(&surface, &visible, rect, 0);

    expect_pixel("the outer edge's top left is white", 100, 100, WHITE);
    expect_pixel("its bottom right is black", 239, 131, BLACK);
    expect_pixel("the inner edge's top left is light", 101, 101, LIGHT_3D);
    expect_pixel("its bottom right is shadow", 238, 130, SHADOW);
    expect_pixel("the face", 110, 110, LIGHT);
    expect_pixel("nothing outside", 99, 99, SENTINEL);

    reset();
    gui_paint_button(&surface, &visible, rect, GUI_BUTTON_DOWN);
    expect_pixel("pushed, the outer top left is black", 100, 100, BLACK);
    expect_pixel("and its bottom right white", 239, 131, WHITE);
    expect_pixel("the inner top left shadow", 101, 101, SHADOW);

    reset();
    gui_paint_button(&surface, &visible, rect, GUI_BUTTON_DEFAULT);
    expect_pixel("a default one's frame is black", 100, 100, BLACK);
    expect_pixel("its edges are inside it", 101, 101, WHITE);
    expect_pixel("all round", 238, 130, BLACK);

    reset();
    gui_paint_button(&surface, &visible, rect, GUI_BUTTON_DOWN | GUI_BUTTON_DEFAULT);
    expect_pixel("a held default one keeps its frame", 100, 100, BLACK);
    expect_pixel("with a line of shadow inside", 101, 101, SHADOW);
    expect_pixel("all round it", 238, 130, SHADOW);
    expect_pixel("and then the face", 102, 102, LIGHT);
    expect_pixel("to the other corner", 237, 129, LIGHT);

    reset();
    gui_paint_button(&surface, &visible, rect, 0);
    gui_paint_button_focus(&surface, &visible, rect, (RECT) {103, 103, 237, 129}, 0);
    expect_pixel("the focus rectangle has a dot where x+y is odd", 104, 103, BLACK);
    expect_pixel("dotted", 105, 103, LIGHT);
    expect_pixel("down its left side too", 103, 104, BLACK);
    expect_pixel("and on its right, at 136 in, by the same count", 236, 105, BLACK);
    expect_pixel("not a row above", 236, 104, LIGHT);
    expect_pixel("and its bottom, at 28 down", 105, 128, BLACK);
    expect_pixel("not a column before", 104, 128, LIGHT);

    reset();
    gui_paint_button(&surface, &visible, rect, GUI_BUTTON_DEFAULT);
    gui_paint_button_focus(&surface, &visible, rect, (RECT) {104, 104, 236, 128}, 0);
    expect_pixel("a default button's is four in, dotted the same way", 105, 104, BLACK);
    expect_pixel("dotted", 106, 104, LIGHT);
    expect_pixel("down its left side", 104, 105, BLACK);

    reset();
    gui_paint_button(&surface, &visible, rect, GUI_BUTTON_BEFORE_95);
    expect_pixel("3.x: the outer top left is light", 100, 100, LIGHT_3D);
    expect_pixel("the inner one white", 101, 101, WHITE);
    expect_pixel("the bottom right as ever", 239, 131, BLACK);
    expect_pixel("both edges", 238, 130, SHADOW);
    expect_pixel("the face too", 110, 110, LIGHT);

    reset();
    gui_paint_button(&surface, &visible, rect, GUI_BUTTON_DOWN | GUI_BUTTON_BEFORE_95);
    expect_pixel("3.x: pushed, the outer top left is shadow", 100, 100, SHADOW);
    expect_pixel("the inner one black", 101, 101, BLACK);
    expect_pixel("the bottom right white as ever", 239, 131, WHITE);

    reset();
    gui_paint_button(&surface, &visible, rect,
                     GUI_BUTTON_DOWN | GUI_BUTTON_DEFAULT | GUI_BUTTON_BEFORE_95);
    expect_pixel("3.x: a held default one keeps its line of shadow", 101, 101, SHADOW);

    reset();
    gui_paint_button(&surface, &visible, rect, GUI_BUTTON_CHECKED);
    expect_pixel("checked, its edges are sunken", 100, 100, BLACK);
    expect_pixel("both", 101, 101, SHADOW);
    expect_pixel("its face a checkerboard from its corner", 102, 102, LIGHT);
    expect_pixel("with white", 103, 102, WHITE);
    gui_paint_button_focus(&surface, &visible, rect, (RECT) {103, 103, 237, 129},
                           GUI_BUTTON_CHECKED);
    expect_pixel("the focus's dots are on the white", 104, 103, 0x003F3F3F);
    expect_pixel("and only there", 105, 103, LIGHT);

    GuiRegion corner;

    reset();
    gui_region_init(&corner, (RECT) {100, 100, 120, 110});
    gui_paint_button(&surface, &corner, rect, 0);
    expect_pixel("drawn inside the region", 110, 105, LIGHT);
    expect_pixel("and nowhere else", 130, 115, SENTINEL);
}

/* How many pixels are of a colour, and the last of them down and right. */
static uint32_t count_color(uint32_t color, int32_t *last_x_out, int32_t *last_y_out)
{
    uint32_t count = 0;

    for (int32_t y = 0; y < HEIGHT; y++) {
        for (int32_t x = 0; x < WIDTH; x++) {
            if (gfx_surface_read(&surface, (uint32_t) x, (uint32_t) y) == color) {
                count++;
                *last_x_out = x;
                *last_y_out = y;
            }
        }
    }

    return count;
}

/* Disabled, a label is embossed: its shape in the shadow over the highlight. */
static void test_label_grayed(void)
{
    RECT rect = {100, 100, 240, 132};
    GuiRegion clip;
    GfxFace face = spleen();
    int32_t last_x = 0;
    int32_t last_y = 0;

    gui_region_init(&clip, rect);
    reset();
    gui_paint_label(&surface, &clip, 150, 105, &face, "OK", gui_system_color(GUI_COLOR_BTNTEXT));

    uint32_t inked = count_color(BLACK, &last_x, &last_y);

    host_expect("the label is drawn", inked > 0);

    reset();
    gui_paint_label_grayed(&surface, &clip, 150, 105, &face, "OK");
    host_expect_u32("disabled, nothing of the label is in the text colour",
                    count_color(BLACK, &last_x, &last_y), 0);
    host_expect_u32("the label's shape is in the shadow colour",
                    count_color(SHADOW, &last_x, &last_y), inked);
    expect_pixel("with the highlight a pixel down and right of it", last_x + 1, last_y + 1, WHITE);
}

/*
 * A label's '&' is not drawn: "&Yes" is "Yes" with its Y underlined, as
 * wide as the Y's advance, on the row below the baseline, and "&&" shows a
 * single '&' with no underline: in Spleen's fixed cells and in MS Sans Serif
 * 8's proportional ones.
 */
static void check_label_mnemonic(const GfxFace *face)
{
    static uint32_t plain[WIDTH * HEIGHT];
    RECT rect = {100, 100, 175, 123};
    GuiRegion clip;
    GfxColor text = gui_system_color(GUI_COLOR_BTNTEXT);
    uint32_t changed = 0;
    uint32_t not_black = 0;
    int32_t row = -1;
    bool one_row = true;
    int32_t first_x = WIDTH;

    gui_region_init(&clip, rect);
    reset();
    gui_paint_label(&surface, &clip, 110, 104, face, "Yes", text);
    memcpy(plain, storage, sizeof(plain));
    reset();
    gui_paint_label(&surface, &clip, 110, 104, face, "&Yes", text);

    for (int32_t y = 0; y < HEIGHT; y++) {
        for (int32_t x = 0; x < WIDTH; x++) {
            uint32_t at = (uint32_t) (y * WIDTH + x);

            if (storage[at] == plain[at]) {
                continue;
            }
            changed++;
            not_black += gfx_surface_read(&surface, (uint32_t) x, (uint32_t) y) != BLACK ? 1 : 0;
            one_row = one_row && (row < 0 || row == y);
            row = y;
            first_x = x < first_x ? x : first_x;
        }
    }
    host_expect_u32("the underline is the Y's advance wide", changed,
                    (uint32_t) gfx_face_advance(face, 'Y'));
    host_expect("on one row, in black, and nothing else changes", one_row && not_black == 0);
    host_expect_u32("the row below the baseline", (uint32_t) row,
                    (uint32_t) (104 + gfx_face_ascent(face) + 1));
    host_expect_u32("under the Y, where the text starts", (uint32_t) first_x, 110);

    reset();
    gui_paint_label(&surface, &clip, 110, 104, face, "A&&B", text);
    memcpy(plain, storage, sizeof(plain));
    reset();
    gui_paint_label(&surface, &clip, 110, 104, face, "A&B", text);
    host_expect("a doubled '&' is one, not underlining",
                memcmp(plain, storage, sizeof(plain)) != 0);
}

static void test_label_mnemonic(void)
{
    GfxFace fixed = spleen();
    GfxFace dialog = face_named("MS Sans Serif", 13);

    check_label_mnemonic(&fixed);
    host_expect("MS Sans Serif 8 is in the table", dialog.font != gfx_font_system());
    host_expect("and proportional",
                gfx_face_advance(&dialog, 'i') < gfx_face_advance(&dialog, 'W'));
    check_label_mnemonic(&dialog);
}

/*
 * A bar whose track a program's brush fills is edged along its sides, two
 * pixels each, shadow outside and face inside, the brush between (Q32SBAR,
 * h_red): across a 16 pixel bar, away from its arrows and thumb.
 */
static void test_bar_track_sides(void)
{
    GfxColor red = GFX_RGB(0xFF, 0x00, 0x00);
    GuiRegion visible;
    GuiBarLook look;

    reset();
    memset(&look, 0, sizeof(look));
    look.rect = (RECT) {10, 10, 210, 26};
    look.bar.max = 100;
    look.held = GuiScrollPartNone;
    look.track = (GuiTrack) {red, red, red, red, 0, 0, true};
    gui_region_init(&visible, look.rect);
    gui_paint_bar(&surface, &visible, &look);

    expect_pixel("the shadow above", 150, 10, SHADOW);
    expect_pixel("the face inside it", 150, 11, LIGHT);
    expect_pixel("the brush", 150, 12, red);
    expect_pixel("the brush still", 150, 23, red);
    expect_pixel("the face below", 150, 24, LIGHT);
    expect_pixel("the shadow below", 150, 25, SHADOW);

    reset();
    look.track.sides = false;
    gui_paint_bar(&surface, &visible, &look);
    expect_pixel("without sides, the brush to the edge", 150, 10, red);
}

void test_gui_paint(void)
{
    test_frame_pixels();
    test_frame_menu_edge();
    test_caption();
    test_caption_ellipsis();
    test_caption_first_letter();
    test_caption_disabled_button();
    test_caption_help_button();
    test_caption_grayed_close();
    test_check_mark_disabled();
    test_check_mark_held();
    test_check_mark_third_state();
    test_menu_submenu_arrow();
    test_bar_pictures();
    test_covered();
    test_desktop_and_brushes();
    test_rects();
    test_dcs();
    test_button();
    test_label_grayed();
    test_label_mnemonic();
    test_bar_track_sides();
}
