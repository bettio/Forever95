/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "user32.h"

#include "gui_gateway.h"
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
}

void user32_draw_end(void)
{
    User32Desktop *state = user32_desktop();
    GfxSurface *surface = user32_surface();

    if (drawing_depth == 0 || --drawing_depth != 0) {
        return;
    }

    if (hidden_for_drawing && surface != NULL) {
        gfx_cursor_show(&state->cursor, surface, state->pointer.x, state->pointer.y);
    }
    hidden_for_drawing = false;
}

void user32_move_cursor(void)
{
    User32Desktop *state = user32_desktop();
    GfxSurface *surface = user32_surface();

    if (surface == NULL || !state->pointer.seen) {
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
