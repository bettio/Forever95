/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "user32.h"

#include "gui_input.h"
#include "gui_scrollbar.h"
#include "process.h"
#include "user32_internal.h"

/*
 * A window's own scroll bars, SB_HORZ and SB_VERT, as Q23SCROL measured
 * them on Windows 95: their state is gui_scrollbar's, whether one shows is
 * WS_HSCROLL or WS_VSCROLL in the window's style, and showing or hiding one
 * changes the frame where the window is, with SetWindowPos's messages.
 * There is no SCROLLBAR class, so SB_CTL names nothing. Only the window's
 * own thread changes its bars, as only it can be sent those messages here
 * (PROVISIONAL); any thread may read them.
 */

/* The bar a press is tracking, whose GetScrollInfo answers the drag's position. */
static struct
{
    uint32_t hwnd;
    uint32_t bar;
    bool active;
    /* The last position a thumb drag reached, kept after it ends (Q23SCROL, hbar_click). */
    int32_t pos;
} tracking;

void user32_scroll_tracking(uint32_t hwnd, uint32_t bar, bool active)
{
    tracking.hwnd = hwnd;
    tracking.bar = bar;
    tracking.active = active;
}

void user32_scroll_track_pos(int32_t pos)
{
    tracking.pos = pos;
}

static uint32_t style_bit(uint32_t bar)
{
    return bar == SB_VERT ? WS_VSCROLL : WS_HSCROLL;
}

/* The window's bar that @p bar names, for a caller allowed to change it or only to read it. */
static GuiWindow *bar_window(const GuiCall *call, DWORD hwnd, DWORD bar, bool change)
{
    GuiWindow *window = user32_window(hwnd);

    if (window == NULL || window->destroying || (bar != SB_HORZ && bar != SB_VERT) ||
        (change && window->owner_tid != call->context.tid)) {
        return NULL;
    }

    return window;
}

/*
 * Show or hide bars by their style bits and give the window its new frame,
 * once for both; false if nothing changed.
 */
static bool set_shown(const GuiCall *call, uint32_t hwnd, uint32_t bits, bool shown)
{
    GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        return false;
    }

    uint32_t style = shown ? window->style | bits : window->style & ~bits;

    if (style == window->style) {
        return false;
    }
    window->style = style;
    user32_reframe(call, hwnd);

    return true;
}

/* A change that keeps the frame is drawn now, if the caller asked and the bar shows. */
static void after_change(const GuiCall *call, uint32_t hwnd, uint32_t bar,
                         gui_scroll_visibility_t visibility, bool redraw)
{
    if (visibility == GuiScrollShow && set_shown(call, hwnd, style_bit(bar), true)) {
        return;
    }
    if (visibility == GuiScrollHide && set_shown(call, hwnd, style_bit(bar), false)) {
        return;
    }
    if (redraw) {
        user32_paint_scroll_bar(hwnd, bar);
    }
}

static int32_t change_bar(const GuiCall *call, DWORD hwnd, DWORD bar, const GuiScrollChange *change,
                          BOOL bRedraw)
{
    GuiWindow *window = bar_window(call, hwnd, bar, true);

    if (window == NULL) {
        return 0;
    }

    gui_scroll_visibility_t visibility;
    int32_t pos = gui_scrollbar_set(&window->scroll[bar], change, &visibility);

    after_change(call, hwnd, bar, visibility, bRedraw != FALSE);

    return pos;
}

void user32_scroll_change(const GuiCall *call, uint32_t hwnd, uint32_t bar,
                          const GuiScrollChange *change)
{
    GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        return;
    }

    gui_scroll_visibility_t visibility;

    (void) gui_scrollbar_set(&window->scroll[bar], change, &visibility);
    after_change(call, hwnd, bar, visibility, true);
}

LONG WINAPI u32_SetScrollInfo(DWORD hWnd, LONG fnBar, const SCROLLINFO *lpsi, BOOL fRedraw)
{
    GuiCall call;
    SCROLLINFO info;
    LONG pos = 0;

    gui_gateway_enter(&call, GuiOpScrollBar);

    if (process_copy_in(&info, lpsi, sizeof(info)) && info.cbSize == sizeof(SCROLLINFO)) {
        GuiScrollChange change = {info.fMask, info.nMin, info.nMax, info.nPage, info.nPos};

        pos = change_bar(&call, hWnd, (DWORD) fnBar, &change, fRedraw);
    }

    gui_gateway_leave(&call);

    return pos;
}

BOOL WINAPI u32_GetScrollInfo(DWORD hWnd, LONG fnBar, SCROLLINFO *lpsi)
{
    GuiCall call;
    SCROLLINFO info;
    BOOL answered = FALSE;

    gui_gateway_enter(&call, GuiOpQuery);

    const GuiWindow *window = bar_window(&call, hWnd, (DWORD) fnBar, false);

    if (window != NULL && process_copy_in(&info, lpsi, sizeof(info)) &&
        info.cbSize == sizeof(SCROLLINFO)) {
        const GuiScrollBar *bar = &window->scroll[fnBar];

        if ((info.fMask & GUI_SIF_RANGE) != 0) {
            info.nMin = bar->min;
            info.nMax = bar->max;
        }
        if ((info.fMask & GUI_SIF_PAGE) != 0) {
            info.nPage = bar->page;
        }
        if ((info.fMask & GUI_SIF_POS) != 0) {
            info.nPos = bar->pos;
        }
        if ((info.fMask & GUI_SIF_TRACKPOS) != 0) {
            bool tracked =
                tracking.active && tracking.hwnd == hWnd && tracking.bar == (DWORD) fnBar;

            info.nTrackPos = tracked ? tracking.pos : bar->track;
        }
        answered = process_copy_out(lpsi, &info, sizeof(info)) ? TRUE : FALSE;
    }

    gui_gateway_leave(&call);

    return answered;
}

LONG WINAPI u32_SetScrollPos(DWORD hWnd, LONG nBar, LONG nPos, BOOL bRedraw)
{
    GuiCall call;
    LONG old = 0;

    gui_gateway_enter(&call, GuiOpScrollBar);

    const GuiWindow *window = bar_window(&call, hWnd, (DWORD) nBar, true);

    if (window != NULL) {
        GuiScrollChange change = {GUI_SIF_POS, 0, 0, 0, nPos};

        old = window->scroll[nBar].pos;
        (void) change_bar(&call, hWnd, (DWORD) nBar, &change, bRedraw);
    }

    gui_gateway_leave(&call);

    return old;
}

LONG WINAPI u32_GetScrollPos(DWORD hWnd, LONG nBar)
{
    GuiCall call;
    LONG pos = 0;

    gui_gateway_enter(&call, GuiOpQuery);

    const GuiWindow *window = bar_window(&call, hWnd, (DWORD) nBar, false);

    if (window != NULL) {
        pos = window->scroll[nBar].pos;
    }

    gui_gateway_leave(&call);

    return pos;
}

BOOL WINAPI u32_SetScrollRange(DWORD hWnd, LONG nBar, LONG nMinPos, LONG nMaxPos, BOOL bRedraw)
{
    GuiCall call;
    BOOL set = FALSE;

    gui_gateway_enter(&call, GuiOpScrollBar);

    if (bar_window(&call, hWnd, (DWORD) nBar, true) != NULL) {
        GuiScrollChange change = {GUI_SIF_RANGE, nMinPos, nMaxPos, 0, 0};

        (void) change_bar(&call, hWnd, (DWORD) nBar, &change, bRedraw);
        set = TRUE;
    }

    gui_gateway_leave(&call);

    return set;
}

BOOL WINAPI u32_GetScrollRange(DWORD hWnd, LONG nBar, LONG *lpMinPos, LONG *lpMaxPos)
{
    GuiCall call;
    BOOL answered = FALSE;

    gui_gateway_enter(&call, GuiOpQuery);

    const GuiWindow *window = bar_window(&call, hWnd, (DWORD) nBar, false);

    if (window != NULL) {
        LONG min = window->scroll[nBar].min;
        LONG max = window->scroll[nBar].max;

        answered = process_copy_out(lpMinPos, &min, sizeof(min)) &&
                           process_copy_out(lpMaxPos, &max, sizeof(max))
                       ? TRUE
                       : FALSE;
    }

    gui_gateway_leave(&call);

    return answered;
}

/* ShowScrollBar answers TRUE whether or not anything changed (Q23SCROL). */
BOOL WINAPI u32_ShowScrollBar(DWORD hWnd, LONG wBar, BOOL bShow)
{
    GuiCall call;
    BOOL done = FALSE;

    gui_gateway_enter(&call, GuiOpScrollBar);

    DWORD bar = wBar == (LONG) SB_BOTH ? SB_VERT : (DWORD) wBar;

    if (bar_window(&call, hWnd, bar, true) != NULL) {
        uint32_t bits = wBar == (LONG) SB_BOTH ? WS_VSCROLL | WS_HSCROLL : style_bit(bar);

        (void) set_shown(&call, hWnd, bits, bShow != FALSE);
        done = TRUE;
    }

    gui_gateway_leave(&call);

    return done;
}

/* EnableScrollBar answers FALSE when the arrows already were as asked (Q23SCROL). */
BOOL WINAPI u32_EnableScrollBar(DWORD hWnd, DWORD wSBflags, DWORD wArrows)
{
    GuiCall call;
    BOOL changed = FALSE;

    gui_gateway_enter(&call, GuiOpScrollBar);

    GuiWindow *window = user32_window(hWnd);

    for (uint32_t bar = SB_HORZ; bar <= SB_VERT; bar++) {
        if ((wSBflags == SB_BOTH || wSBflags == bar) &&
            bar_window(&call, hWnd, bar, true) != NULL &&
            gui_scrollbar_enable(&window->scroll[bar], wArrows)) {
            changed = TRUE;
            user32_paint_scroll_bar(hWnd, bar);
        }
    }

    gui_gateway_leave(&call);

    return changed;
}

UINT WINAPI u32_GetDoubleClickTime(void)
{
    return GUI_DOUBLE_CLICK_MS;
}

BOOL WINAPI u32_IsZoomed(DWORD hWnd)
{
    GuiCall call;
    BOOL zoomed = FALSE;

    gui_gateway_enter(&call, GuiOpQuery);

    const GuiWindow *window = user32_window(hWnd);

    if (window != NULL && (window->style & WS_MAXIMIZE) != 0) {
        zoomed = TRUE;
    }

    gui_gateway_leave(&call);

    return zoomed;
}
