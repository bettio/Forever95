/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "user32.h"

#include "draw.h"
#include "gui_frame.h"
#include "gui_gateway.h"
#include "libk.h"
#include "process.h"
#include "scheduler.h"
#include "user32_internal.h"

/*
 * A stock cursor's handle. There is no pointer on screen yet, so a cursor is
 * only a name a program keeps in its window class; each stock one gets a
 * handle of its own that never changes, as Windows 95's did (Q07HANDL).
 */
#define CURSOR_HANDLE_BASE 0x1500U

static const uint32_t stock_cursors[] = {
    IDC_ARROW,    IDC_IBEAM,    IDC_WAIT,   IDC_CROSS,  IDC_UPARROW, IDC_SIZE, IDC_ICON,
    IDC_SIZENWSE, IDC_SIZENESW, IDC_SIZEWE, IDC_SIZENS, IDC_SIZEALL, IDC_NO,   IDC_APPSTARTING,
};

/*
 * A name whose upper sixteen bits are zero is a resource number, which is how
 * the IDC_ constants reach it. A program's own cursors live in its resources,
 * which nothing reads yet, so those are not found (PROVISIONAL, ADR-072).
 */
/*
 * The software cursor (ADR-084). It is only ever changed here, at a safe
 * point or inside one drawing call, so nothing can draw while it is half
 * moved.
 */
static uint32_t drawing_depth;
static bool hidden_for_drawing;

/*
 * SetCursor's cursor and ShowCursor's count, which shows the cursor from 0
 * up (Q19DRAW). Only the arrow has a shape, so any other cursor is drawn as
 * the arrow (PROVISIONAL); a NULL one hides it.
 */
static uint32_t current_cursor = CURSOR_HANDLE_BASE;
static int32_t display_count;

static bool cursor_wanted(void)
{
    return display_count >= 0 && current_cursor != 0;
}

/*
 * A drag outline is drawn over everything, the cursor aside, by inverting
 * a halftone band as wide as a sizing frame (PROVISIONAL: its pixels could
 * not be read back on Windows 95, whose screen is locked while it drags).
 * Like the cursor, it is taken off before anything is drawn under it and put
 * back after, so nothing drawn meanwhile is left inverted.
 */
static RECT outline;
static bool outline_shown;
static bool outline_hidden_for_drawing;

static void invert_outline(GfxSurface *surface)
{
    int32_t width = GUI_FRAME_THICK;
    GfxRect band[4] = {
        gfx_rect(outline.left, outline.top, outline.right, outline.top + width),
        gfx_rect(outline.left, outline.bottom - width, outline.right, outline.bottom),
        gfx_rect(outline.left, outline.top + width, outline.left + width, outline.bottom - width),
        gfx_rect(outline.right - width, outline.top + width, outline.right, outline.bottom - width),
    };

    for (uint32_t index = 0; index < 4; index++) {
        gfx_invert_halftone(surface, NULL, band[index]);
    }
}

static bool touches_outline(RECT bounds)
{
    return outline_shown && !gui_rect_is_empty(gui_rect_intersect(bounds, outline));
}

/*
 * The caret (ADR-097): one for the system, owned by the window with the
 * focus that made it, inverted over the screen like the outline and taken
 * off and put back around any drawing under it. It blinks every 530
 * milliseconds, Windows 95's GetCaretBlinkTime, where blinking is asked for;
 * the test kernel leaves it lit so that a frame does not depend on when it
 * is taken.
 */
#define CARET_BLINK_TICKS 53U

typedef struct Caret
{
    uint32_t owner;
    int32_t x;
    int32_t y;
    int32_t width;
    int32_t height;
    bool lit;
    /* Where it is inverted on the screen now, when drawn. */
    bool drawn;
    RECT screen;
    uint32_t toggled_at;
} Caret;

static Caret caret;
static POINT caret_position;
static bool caret_blinks;
static bool caret_hidden_for_drawing;

static bool touches_caret(RECT bounds)
{
    return caret.drawn && !gui_rect_is_empty(gui_rect_intersect(bounds, caret.screen));
}

static void caret_draw(GfxSurface *surface);

static void invert_caret(GfxSurface *surface)
{
    GfxRect rect =
        gfx_rect(caret.screen.left, caret.screen.top, caret.screen.right, caret.screen.bottom);
    uint32_t mask = gfx_surface_pack(surface, GFX_RGB(0xFF, 0xFF, 0xFF));
    GfxRect area = gfx_rect_intersect(rect, gfx_surface_bounds(surface));

    for (int32_t y = area.top; y < area.bottom; y++) {
        uint32_t *row = gfx_surface_row(surface, (uint32_t) y);

        for (int32_t x = area.left; x < area.right; x++) {
            row[x] ^= mask;
        }
    }
}

void user32_draw_begin(const GuiRegion *region)
{
    User32Desktop *state = user32_desktop();
    GfxSurface *surface = user32_surface();

    if (drawing_depth++ != 0 || surface == NULL) {
        return;
    }

    RECT bounds = gui_region_bounds(region);

    if (gfx_cursor_covers(&state->cursor,
                          gfx_rect(bounds.left, bounds.top, bounds.right, bounds.bottom))) {
        gfx_cursor_hide(&state->cursor, surface);
        hidden_for_drawing = true;
    }
    if (touches_outline(bounds)) {
        invert_outline(surface);
        outline_hidden_for_drawing = true;
    }
    if (touches_caret(bounds)) {
        invert_caret(surface);
        caret.drawn = false;
        caret_hidden_for_drawing = true;
    }
}

void user32_draw_end(void)
{
    User32Desktop *state = user32_desktop();
    GfxSurface *surface = user32_surface();

    if (drawing_depth == 0 || --drawing_depth != 0) {
        return;
    }

    if (caret_hidden_for_drawing && surface != NULL) {
        caret_hidden_for_drawing = false;
        caret_draw(surface);
    }
    caret_hidden_for_drawing = false;
    if (outline_hidden_for_drawing && surface != NULL) {
        invert_outline(surface);
    }
    outline_hidden_for_drawing = false;
    if (hidden_for_drawing && surface != NULL) {
        gfx_cursor_show(&state->cursor, surface, state->pointer.x, state->pointer.y);
    }
    hidden_for_drawing = false;
}

/* Drawn and taken away between user32_draw_begin and end, so the cursor stays whole. */
static void toggle_outline(RECT rect)
{
    GfxSurface *surface = user32_surface();
    GuiRegion area;

    if (surface == NULL) {
        return;
    }

    gui_region_init(&area, rect);
    user32_draw_begin(&area);
    outline = rect;
    invert_outline(surface);
    user32_draw_end();
}

void user32_show_outline(RECT rect)
{
    if (outline_shown && outline.left == rect.left && outline.top == rect.top &&
        outline.right == rect.right && outline.bottom == rect.bottom) {
        return;
    }

    user32_hide_outline();
    toggle_outline(rect);
    outline_shown = true;
}

void user32_hide_outline(void)
{
    if (!outline_shown) {
        return;
    }

    outline_shown = false;
    toggle_outline(outline);
}

void user32_move_cursor(void)
{
    User32Desktop *state = user32_desktop();
    GfxSurface *surface = user32_surface();

    if (surface == NULL || !state->pointer.seen) {
        return;
    }
    if (!cursor_wanted()) {
        gfx_cursor_hide(&state->cursor, surface);
        return;
    }
    if (state->cursor.shown && state->cursor.x == state->pointer.x &&
        state->cursor.y == state->pointer.y) {
        return;
    }

    gfx_cursor_hide(&state->cursor, surface);
    gfx_cursor_show(&state->cursor, surface, state->pointer.x, state->pointer.y);
}

uint32_t user32_arrow_cursor(void)
{
    return CURSOR_HANDLE_BASE;
}

DWORD WINAPI u32_SetCursor(DWORD hCursor)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpCursor);

    uint32_t previous = current_cursor;

    current_cursor = hCursor;
    user32_move_cursor();

    gui_gateway_leave(&call);

    return previous;
}

LONG WINAPI u32_ShowCursor(BOOL bShow)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpCursor);

    display_count += bShow ? 1 : -1;

    LONG count = display_count;

    user32_move_cursor();

    gui_gateway_leave(&call);

    return count;
}

DWORD WINAPI u32_LoadCursorA(DWORD hInstance, const char *lpCursorName)
{
    GuiCall call;
    uint32_t name = (uint32_t) (uintptr_t) lpCursorName;
    DWORD cursor = 0;

    gui_gateway_enter(&call, GuiOpLoadCursor);

    if (hInstance == 0 && (name & 0xFFFF0000U) == 0) {
        for (uint32_t index = 0; index < sizeof(stock_cursors) / sizeof(stock_cursors[0]);
             index++) {
            if (stock_cursors[index] == name) {
                cursor = CURSOR_HANDLE_BASE + index * 4;
            }
        }
    }

    gui_gateway_leave(&call);

    return cursor;
}

/* The caret goes on where its window's client is now, if it is lit and shown. */
static void caret_draw(GfxSurface *surface)
{
    const GuiWindow *window = user32_window(caret.owner);

    if (caret.drawn || !caret.lit || window == NULL ||
        !gui_window_shown(&user32_desktop()->windows, window)) {
        return;
    }

    RECT screen = {window->client.left + caret.x, window->client.top + caret.y,
                   window->client.left + caret.x + caret.width,
                   window->client.top + caret.y + caret.height};

    caret.screen = gui_rect_intersect(screen, window->client);
    caret.drawn = true;
    invert_caret(surface);
}

static void caret_undraw(GfxSurface *surface)
{
    if (caret.drawn) {
        invert_caret(surface);
        caret.drawn = false;
    }
}

/* Changed inside a drawing, so that the cursor and the outline stay whole. */
static void caret_change(uint32_t owner, int32_t x, int32_t y, int32_t width, int32_t height,
                         bool lit)
{
    GfxSurface *surface = user32_surface();
    GuiRegion area;
    RECT screen = {0, 0, GUI_SCREEN_WIDTH, GUI_SCREEN_HEIGHT};

    if (surface != NULL) {
        gui_region_init(&area, screen);
        user32_draw_begin(&area);
        caret_undraw(surface);
    }

    caret.owner = owner;
    caret.x = x;
    caret.y = y;
    caret.width = width;
    caret.height = height;
    caret.lit = lit;
    caret.toggled_at = scheduler_ticks();

    if (surface != NULL) {
        caret_draw(surface);
        caret_hidden_for_drawing = false;
        user32_draw_end();
    }
}

void user32_caret_create(uint32_t owner, int32_t width, int32_t height)
{
    caret_change(owner, caret_position.x, caret_position.y, width, height, true);
}

void user32_caret_destroy(uint32_t owner)
{
    if (caret.owner == owner) {
        caret_change(0, caret.x, caret.y, 0, 0, false);
    }
}

void user32_caret_move(uint32_t owner, int32_t x, int32_t y)
{
    caret_position.x = x;
    caret_position.y = y;
    if (caret.owner == owner) {
        caret_change(owner, x, y, caret.width, caret.height, true);
    }
}

POINT user32_caret_position(void)
{
    return caret_position;
}

void user32_set_caret_blink(bool blinks)
{
    caret_blinks = blinks;
}

void user32_caret_blink(void)
{
    if (!caret_blinks || caret.owner == 0 ||
        scheduler_ticks() - caret.toggled_at < CARET_BLINK_TICKS) {
        return;
    }

    caret_change(caret.owner, caret.x, caret.y, caret.width, caret.height, !caret.lit);
}

BOOL WINAPI u32_GetCaretPos(POINT *lpPoint)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpGetCaretPos);

    POINT position = caret_position;
    BOOL result = process_copy_out(lpPoint, &position, sizeof(position)) ? TRUE : FALSE;

    gui_gateway_leave(&call);

    return result;
}
