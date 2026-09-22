/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "user32.h"

#include "display.h"
#include "gui_paint.h"
#include "gui_queue.h"
#include "libk.h"
#include "process.h"
#include "user32_internal.h"

/* What WM_GETTEXT is sent with when the frame needs the title. */
#define CAPTION_TEXT_SIZE 256U

GfxSurface *user32_surface(void)
{
    return display_desktop();
}

static RECT screen_rect(const GfxSurface *surface)
{
    RECT screen = {0, 0, (int32_t) surface->width, (int32_t) surface->height};

    return screen;
}

void user32_visible(const GuiWindow *window, RECT limit, GuiRegion *region_out)
{
    GfxSurface *surface = user32_surface();

    if (surface == NULL) {
        gui_region_init(region_out, limit);
        return;
    }

    gui_window_visible_region(&user32_desktop()->windows, window, screen_rect(surface), region_out);
    gui_region_intersect(region_out, limit);
}

void user32_paint_desktop(RECT area)
{
    GfxSurface *surface = user32_surface();
    GuiWindows *windows = &user32_desktop()->windows;
    GuiRegion shown;

    if (surface == NULL) {
        return;
    }

    gui_region_init(&shown, gui_rect_intersect(area, screen_rect(surface)));
    for (uint32_t depth = 0;; depth++) {
        const GuiWindow *window = gui_window_at_depth(windows, depth);

        if (window == NULL) {
            break;
        }
        if (window->visible) {
            gui_region_subtract(&shown, window->window);
        }
    }

    gui_paint_desktop(surface, &shown);
}

static RECT client_size(const GuiWindow *window)
{
    RECT client = {0, 0, window->client.right - window->client.left,
                   window->client.bottom - window->client.top};

    return client;
}

/* A rectangle in the client's coordinates, moved to the screen's. */
static RECT to_screen(const GuiWindow *window, RECT rect)
{
    RECT moved = {rect.left + window->client.left, rect.top + window->client.top,
                  rect.right + window->client.left, rect.bottom + window->client.top};

    return moved;
}

/*
 * The frame asks the window for its title, as Windows 95's does when it draws
 * the caption (Q01CREAT), and draws what the window answers.
 */
static void ask_title(const GuiCall *call, uint32_t hwnd, char *title, uint32_t size)
{
    static const uint8_t buffer[CAPTION_TEXT_SIZE];
    uint32_t address = 0;

    title[0] = '\0';

    if (user32_send_with(call, hwnd, WM_GETTEXT, CAPTION_TEXT_SIZE - 1, buffer, sizeof(buffer),
                         &address, NULL) &&
        process_user_string(title, size, (const char *) (uintptr_t) address) != UserAccessOk) {
        title[0] = '\0';
    }
}

void user32_paint_nonclient(const GuiCall *call, uint32_t hwnd, bool caption_only)
{
    char title[GUI_WINDOW_TITLE_SIZE];
    const GuiWindow *window = user32_window(hwnd);

    if (window == NULL || !window->visible) {
        return;
    }

    ask_title(call, hwnd, title, sizeof(title));

    window = user32_window(hwnd);
    GfxSurface *surface = user32_surface();

    if (window == NULL || !window->visible || surface == NULL) {
        return;
    }

    bool active = user32_desktop()->active == hwnd;
    GuiRegion visible;

    user32_visible(window, window->window, &visible);

    if (caption_only) {
        gui_paint_caption(surface, window, title, active, &visible);
    } else {
        gui_paint_frame(surface, window, title, active, &visible);
    }
}

/*
 * A DC over the part of the client that needs painting, clipped to the
 * screen. What covers the window is taken out at each drawing call instead,
 * since anything may move between the two.
 */
static GuiDc *paint_dc(const GuiCall *call, const GuiWindow *window, RECT client_part)
{
    GfxSurface *surface = user32_surface();
    RECT clip = to_screen(window, gui_rect_intersect(client_part, client_size(window)));

    if (surface != NULL) {
        clip = gui_rect_intersect(clip, screen_rect(surface));
    }

    return gui_dc_create(&user32_desktop()->dcs, call->context.pid, call->context.tid, window->hwnd,
                         window->client.left, window->client.top, clip);
}

bool user32_erase(const GuiCall *call, uint32_t hwnd)
{
    const GuiWindow *window = user32_window(hwnd);
    uint32_t erased = 0;

    if (window == NULL) {
        return false;
    }

    GuiDc *dc = paint_dc(call, window, window->update);

    if (dc == NULL) {
        return false;
    }

    uint32_t hdc = dc->hdc;

    user32_send(call, hwnd, WM_ERASEBKGND, hdc, 0, &erased);
    gui_dc_free(&user32_desktop()->dcs, hdc);

    return erased != 0;
}

/*
 * The update region is validated as the DC is handed out. fErase says the
 * background still needs erasing: 0 when WM_ERASEBKGND was sent and answered
 * that it erased, and when nothing asked for an erase at all (Q03PAINT).
 */
uint32_t user32_begin_paint(const GuiCall *call, uint32_t hwnd, PAINTSTRUCT *paint)
{
    GuiWindow *window = user32_window(hwnd);

    if (window == NULL || window->owner_tid != call->context.tid) {
        return 0;
    }

    bool erase_pending = window->update_erase;

    if (erase_pending) {
        window->update_erase = false;
        erase_pending = !user32_erase(call, hwnd);
    }

    window = user32_window(hwnd);
    if (window == NULL) {
        return 0;
    }

    RECT painted = gui_rect_intersect(window->update, client_size(window));
    GuiDc *dc = paint_dc(call, window, painted);

    if (dc == NULL) {
        return 0;
    }

    memset(&window->update, 0, sizeof(window->update));
    memset(paint, 0, sizeof(*paint));
    paint->hdc = dc->hdc;
    paint->fErase = erase_pending ? TRUE : FALSE;
    paint->rcPaint = painted;

    return dc->hdc;
}

void user32_end_paint(const GuiCall *call, uint32_t hdc)
{
    GuiDcs *dcs = &user32_desktop()->dcs;
    const GuiDc *dc = gui_dc_find(dcs, hdc);

    if (dc != NULL && dc->owner_tid == call->context.tid) {
        gui_dc_free(dcs, hdc);
    }
}

void user32_uncover(RECT area)
{
    user32_paint_desktop(area);
}

DWORD WINAPI u32_BeginPaint(DWORD hWnd, PAINTSTRUCT *lpPaint)
{
    GuiCall call;
    PAINTSTRUCT paint;
    uint32_t hdc = 0;

    gui_gateway_enter(&call, GuiOpBeginPaint);

    if (process_user_writable(lpPaint, sizeof(*lpPaint))) {
        hdc = user32_begin_paint(&call, hWnd, &paint);

        if (hdc != 0 && !process_copy_out(lpPaint, &paint, sizeof(paint))) {
            user32_end_paint(&call, hdc);
            hdc = 0;
        }
    }

    gui_gateway_leave(&call);

    return hdc;
}

BOOL WINAPI u32_EndPaint(DWORD hWnd, const PAINTSTRUCT *lpPaint)
{
    GuiCall call;
    PAINTSTRUCT paint;

    (void) hWnd;
    gui_gateway_enter(&call, GuiOpEndPaint);

    if (process_copy_in(&paint, lpPaint, sizeof(paint))) {
        user32_end_paint(&call, paint.hdc);
    }

    gui_gateway_leave(&call);

    return TRUE;
}

/*
 * The update region grows to hold the rectangle, clipped to the client, and
 * an erase asked for once stays asked for until BeginPaint. Any process may
 * invalidate any window (Q08SCOPE); its owner is woken to paint it.
 */
BOOL WINAPI u32_InvalidateRect(DWORD hWnd, const RECT *lpRect, BOOL bErase)
{
    GuiCall call;
    RECT rect;
    BOOL invalidated = FALSE;

    gui_gateway_enter(&call, GuiOpInvalidate);

    GuiWindow *window = user32_window(hWnd);

    if (window != NULL && (lpRect == NULL || process_copy_in(&rect, lpRect, sizeof(rect)))) {
        RECT client = client_size(window);
        RECT added = lpRect == NULL ? client : gui_rect_intersect(rect, client);

        gui_lock();
        window->update = gui_rect_union(window->update, added);
        window->update_erase = window->update_erase || bErase;
        gui_unlock();

        invalidated = TRUE;
        user32_queue_changed(window->owner_tid);
    }

    gui_gateway_leave(&call);

    return invalidated;
}

/*
 * Windows 95 answers with the rectangle's bottom rather than 1 (Q03PAINT).
 * Programs only test it for non-zero, and an empty client still answers 1 here
 * so that it reads as success.
 */
BOOL WINAPI u32_GetClientRect(DWORD hWnd, RECT *lpRect)
{
    GuiCall call;
    BOOL result = FALSE;

    gui_gateway_enter(&call, GuiOpGetClientRect);

    const GuiWindow *window = user32_window(hWnd);

    if (window != NULL) {
        RECT client = client_size(window);

        if (process_copy_out(lpRect, &client, sizeof(client))) {
            result = client.bottom != 0 ? client.bottom : TRUE;
        }
    }

    gui_gateway_leave(&call);

    return result;
}
