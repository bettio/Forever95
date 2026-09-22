/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "user32.h"

#include "gui_frame.h"
#include "libk.h"
#include "process.h"
#include "user32_internal.h"

/* What WM_GETTEXT is sent with when the frame needs the title. */
#define CAPTION_TEXT_SIZE 256U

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
 * The frame asks the window for its title, as Windows 95's does when it draws
 * the caption (Q01CREAT), and uses the answer.
 */
static void ask_title(const GuiCall *call, uint32_t hwnd, char *title, uint32_t size)
{
    static const uint8_t buffer[CAPTION_TEXT_SIZE];
    uint32_t address = 0;
    uint32_t length = 0;

    title[0] = '\0';

    if (user32_send_with(call, hwnd, WM_GETTEXT, CAPTION_TEXT_SIZE - 1, buffer, sizeof(buffer),
                         &address, &length) &&
        process_user_string(title, size, (const char *) (uintptr_t) address) != UserAccessOk) {
        title[0] = '\0';
    }
}

static uint32_t on_ncactivate(const GuiCall *call, uint32_t hwnd)
{
    const GuiWindow *window = user32_window(hwnd);
    char title[GUI_WINDOW_TITLE_SIZE];

    if (window != NULL && window->visible) {
        ask_title(call, hwnd, title, sizeof(title));
    }

    return TRUE;
}

/* Activation gives the window the keyboard focus, which it is told of. */
static uint32_t on_activate(const GuiCall *call, uint32_t hwnd, uint32_t wparam)
{
    User32Desktop *state = user32_desktop();

    if ((wparam & 0xFFFFU) != WA_INACTIVE && state->focus != hwnd) {
        uint32_t previous = state->focus;

        state->focus = hwnd;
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
            result = on_ncactivate(&call, hWnd);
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
        case WM_PAINT:
            /* Painting nothing still validates, so the paint is not asked for again. */
            memset(&window->update, 0, sizeof(window->update));
            window->update_erase = false;
            break;
        case WM_ERASEBKGND:
            result = window->background != 0 ? TRUE : FALSE;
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
