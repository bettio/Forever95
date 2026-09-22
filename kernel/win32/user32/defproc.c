/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "user32.h"

#include "gui_frame.h"
#include "gui_paint.h"
#include "libk.h"
#include "process.h"
#include "user32_internal.h"

/* A title longer than the window keeps is cut, not refused. */
static void copy_title(GuiWindow *window, uint32_t address)
{
    switch (process_user_string(window->title, sizeof(window->title),
                                (const char *) (uintptr_t) address)) {
    case UserAccessOk:
        return;
    case UserAccessTooLong:
        window->title[sizeof(window->title) - 1] = '\0';
        return;
    default:
        window->title[0] = '\0';
        return;
    }
}

/*
 * The title is the window's own: WM_NCCREATE's default handling is what sets
 * it, so a procedure that answers WM_NCCREATE itself has none.
 */
static uint32_t on_nccreate(GuiWindow *window, uint32_t lparam)
{
    CREATESTRUCTA create;

    if (process_copy_in(&create, (const void *) (uintptr_t) lparam, sizeof(create)) &&
        create.lpszName != 0) {
        copy_title(window, create.lpszName);
    }

    return TRUE;
}

/* With WM_NCCALCSIZE's wParam 0, lParam is the window rectangle to make the client of. */
static uint32_t on_nccalcsize(const GuiWindow *window, uint32_t lparam)
{
    RECT rect;

    if (process_copy_in(&rect, (const void *) (uintptr_t) lparam, sizeof(rect))) {
        rect = gui_frame_client(window->style, rect);
        (void) process_copy_out((void *) (uintptr_t) lparam, &rect, sizeof(rect));
    }

    return 0;
}

static uint32_t on_gettext(const GuiWindow *window, uint32_t size, uint32_t buffer)
{
    uint32_t length = (uint32_t) strlen(window->title);

    if (size == 0) {
        return 0;
    }
    if (length > size - 1) {
        length = size - 1;
    }

    char text[GUI_WINDOW_TITLE_SIZE];

    memcpy(text, window->title, length);
    text[length] = '\0';

    return process_copy_out((void *) (uintptr_t) buffer, text, length + 1) ? length : 0;
}

/*
 * The caption follows what it is told, not which window is the foreground
 * one at the moment: a window is told it lost the foreground before the next
 * one takes it, and another thread's is told later still. It is redrawn only
 * when that changes it: a window the foreground was handed to had its frame
 * redrawn active already, and asks for no title again (Q09EXPOS, destroy_b 13).
 */
static uint32_t on_ncactivate(const GuiCall *call, GuiWindow *window, uint32_t hwnd,
                              uint32_t wparam)
{
    bool active = wparam != 0;

    if (window->active == active) {
        return TRUE;
    }

    window->active = active;
    user32_paint_nonclient(call, hwnd, true);

    return TRUE;
}

/* The class brush, when it names a colour, over what the DC may draw on. */
static uint32_t on_erasebkgnd(const GuiCall *call, const GuiWindow *window, uint32_t hdc)
{
    const GuiDc *dc = gui_dc_find(&user32_desktop()->dcs, hdc);
    GfxSurface *surface = user32_surface();
    GfxColor color;

    if (dc == NULL || dc->owner_tid != call->context.tid ||
        !gui_brush_color(window->background, &color)) {
        return FALSE;
    }

    if (surface != NULL) {
        GuiRegion visible;

        user32_visible(window, dc->clip, &visible);
        gui_paint_fill(surface, &visible, dc->clip, color);
    }

    return TRUE;
}

static void on_paint(const GuiCall *call, uint32_t hwnd)
{
    PAINTSTRUCT paint;
    uint32_t hdc = user32_begin_paint(call, hwnd, &paint);

    if (hdc != 0) {
        user32_end_paint(call, hdc);
    }
}

/*
 * Activation gives the window the keyboard focus. The window that had it is
 * told first, naming the new one, when it is the same thread's (Q09EXPOS,
 * setup 35-36); another application's lost it when it lost the foreground.
 */
static uint32_t on_activate(const GuiCall *call, uint32_t hwnd, uint32_t wparam)
{
    User32Desktop *state = user32_desktop();

    if ((wparam & 0xFFFFU) != WA_INACTIVE && state->focus != hwnd) {
        uint32_t previous = state->focus;
        const GuiWindow *had_focus = user32_window(previous);

        state->focus = hwnd;
        if (had_focus == NULL || had_focus->owner_tid != call->context.tid) {
            previous = 0;
        } else {
            user32_send(call, previous, WM_KILLFOCUS, hwnd, 0, NULL);
        }
        user32_send(call, hwnd, WM_SETFOCUS, previous, 0, NULL);
    }

    return 0;
}

/*
 * What Windows 95's default procedure answers (Q07HANDL): 1 for
 * WM_ERASEBKGND, WM_QUERYOPEN, WM_QUERYENDSESSION and WM_NCACTIVATE, the
 * title's length for WM_GETTEXTLENGTH, and 0 for the rest, WM_CLOSE having
 * destroyed the window first.
 */
DWORD WINAPI u32_DefWindowProcA(DWORD hWnd, DWORD Msg, DWORD wParam, DWORD lParam)
{
    GuiCall call;
    uint32_t result = 0;

    gui_gateway_enter(&call, GuiOpDefWindowProc);

    GuiWindow *window = user32_window(hWnd);

    if (window != NULL) {
        switch (Msg) {
        case WM_NCCREATE:
            result = on_nccreate(window, lParam);
            break;
        case WM_NCCALCSIZE:
            result = on_nccalcsize(window, lParam);
            break;
        case WM_NCACTIVATE:
            result = on_ncactivate(&call, window, hWnd, wParam);
            break;
        case WM_ACTIVATE:
            result = on_activate(&call, hWnd, wParam);
            break;
        case WM_GETTEXT:
            result = on_gettext(window, wParam, lParam);
            break;
        case WM_GETTEXTLENGTH:
            result = (uint32_t) strlen(window->title);
            break;
        case WM_CLOSE:
            user32_destroy_window(&call, hWnd);
            break;
        case WM_NCPAINT:
            user32_paint_nonclient(&call, hWnd, false);
            break;
        case WM_PAINT:
            /* Painting nothing still validates, so the paint is not asked for again. */
            on_paint(&call, hWnd);
            break;
        case WM_ERASEBKGND:
            result = on_erasebkgnd(&call, window, wParam);
            break;
        case WM_QUERYOPEN:
        case WM_QUERYENDSESSION:
            result = TRUE;
            break;
        default:
            break;
        }
    }

    gui_gateway_leave(&call);

    return result;
}
