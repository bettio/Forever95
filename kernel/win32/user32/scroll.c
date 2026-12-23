/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "user32.h"

#include "gui_input.h"
#include "gui_scrollbar.h"
#include "libk.h"
#include "process.h"
#include "user32_internal.h"

/*
 * A window's own scroll bars, SB_HORZ and SB_VERT, as Q23SCROL measured
 * them on Windows 95: their state is gui_scrollbar's, whether one shows is
 * WS_HSCROLL or WS_VSCROLL in the window's style, and showing or hiding one
 * changes the frame where the window is, with SetWindowPos's messages.
 * Only the window's own thread changes its bars, as only it can be sent
 * those messages here (PROVISIONAL); any thread may read them.
 *
 * SB_CTL names the bar a window is, and every call reaches it by sending the
 * window SBM_* messages, as Windows 95 does whatever the window is: a scroll
 * bar control answers them, and any other window through DefWindowProcA
 * (Q32SBAR, calls, sbm and notbar; ADR-136). Its range never shows or hides
 * it; ShowScrollBar shows or hides the window, and EnableScrollBar disables
 * the window for both arrows.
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

bool user32_scroll_tracked(uint32_t hwnd, uint32_t bar, int32_t *pos_out)
{
    if (!tracking.active || tracking.hwnd != hwnd || tracking.bar != bar) {
        return false;
    }
    *pos_out = tracking.pos;

    return true;
}

static uint32_t style_bit(uint32_t bar)
{
    return bar == SB_VERT ? WS_VSCROLL : WS_HSCROLL;
}

/* The window's bar that @p bar names, for a caller allowed to change it or only to read it. */
static GuiWindow *bar_window(const GuiCall *call, DWORD hwnd, DWORD bar, bool change)
{
    GuiWindow *window = user32_window(hwnd);

    if (window == NULL || window->destroying ||
        (change && window->owner_tid != call->context.tid)) {
        return NULL;
    }

    return bar == SB_HORZ || bar == SB_VERT ? window : NULL;
}

/* The window an SB_CTL call is sent to: one of the caller's own (a cross-thread send is not here).
 */
static bool control_window(const GuiCall *call, DWORD hwnd)
{
    const GuiWindow *window = user32_window(hwnd);

    return window != NULL && !window->destroying && window->owner_tid == call->context.tid;
}

/*
 * SetScrollPos's and SetScrollRange's SBM_SETSCROLLINFO, a SCROLLINFO of their
 * own with only what they set.
 */
static uint32_t send_set_info(const GuiCall *call, DWORD hwnd, uint32_t mask, LONG min, LONG max,
                              LONG pos, BOOL redraw)
{
    SCROLLINFO info = {
        .cbSize = sizeof(SCROLLINFO), .fMask = mask, .nMin = min, .nMax = max, .nPos = pos};
    uint32_t result = 0;

    (void) user32_send_with(call, hwnd, SBM_SETSCROLLINFO, (uint32_t) redraw, &info, sizeof(info),
                            NULL, &result);

    return result;
}

/*
 * GetScrollRange's SBM_GETRANGE, into two words of the caller's stack that
 * start at 0: a window that is no bar leaves them so, and the call still
 * answers TRUE (Q32SBAR, notbar). How Windows 95 asks is not measured
 * (PROVISIONAL).
 */
static void send_get_range(const GuiCall *call, DWORD hwnd, LONG *min_out, LONG *max_out)
{
    /* lParam names the payload, so lpMaxPos's word comes first and lpMinPos's after it. */
    LONG words[2] = {0, 0};
    uint32_t address = process_call_user_payload_address(sizeof(words));
    uint32_t placed = 0;

    *min_out = 0;
    *max_out = 0;
    if (user32_send_with(call, hwnd, SBM_GETRANGE, address + sizeof(LONG), words, sizeof(words),
                         &placed, NULL) &&
        placed == address &&
        process_copy_in(words, (const void *) (uintptr_t) placed, sizeof(words))) {
        *max_out = words[0];
        *min_out = words[1];
    }
}

/*
 * Both arrows of a control are the window: disabling them disables it,
 * answering WS_DISABLED's byte (8), or 0 when it already was; enabling them
 * enables a disabled scroll bar, and nothing else. One arrow, or both enabled
 * on an enabled bar, is the bar's own to say (Q32SBAR, esb and notbar).
 */
static BOOL enable_control(const GuiCall *call, DWORD hwnd, DWORD arrows)
{
    const GuiWindow *window = user32_window(hwnd);
    bool disabled = (window->style & WS_DISABLED) != 0;
    uint32_t result = 0;

    if ((arrows & GUI_ESB_DISABLE_BOTH) == GUI_ESB_DISABLE_BOTH) {
        if (disabled) {
            return FALSE;
        }
        (void) user32_enable_window(call, hwnd, false);
        return (BOOL) (WS_DISABLED >> 24);
    }
    if (arrows == 0) {
        if (window->class_atom != USER32_SCROLLBAR_ATOM) {
            return FALSE;
        }
        if (disabled) {
            (void) user32_enable_window(call, hwnd, true);
            return TRUE;
        }
    }
    (void) user32_send(call, hwnd, SBM_ENABLE_ARROWS, arrows, 0, &result);

    return (BOOL) result;
}

/*
 * Show or hide bars by their style bits and give the window its new frame,
 * once for both; false if nothing changed.
 */
bool user32_show_scroll_bars(const GuiCall *call, uint32_t hwnd, uint32_t bits, bool shown)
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
    if (visibility == GuiScrollShow && user32_show_scroll_bars(call, hwnd, style_bit(bar), true)) {
        return;
    }
    if (visibility == GuiScrollHide && user32_show_scroll_bars(call, hwnd, style_bit(bar), false)) {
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

/*
 * A SCROLLINFO of its own size, or the 24 bytes before nTrackPos, as the
 * Win32 headers before Windows 95 laid one out and MFC 3.0 passes it: Paint's
 * and WordPad's views show their bars on Windows 95 (SHOTSPA's PA02). Any
 * other size is refused (Q32SBAR, size0).
 */
#define SCROLLINFO_OLD_SIZE 24U

bool user32_scroll_info_in(SCROLLINFO *info, const void *address)
{
    memset(info, 0, sizeof(*info));
    if (!process_copy_in(&info->cbSize, address, sizeof(info->cbSize)) ||
        (info->cbSize != sizeof(SCROLLINFO) && info->cbSize != SCROLLINFO_OLD_SIZE)) {
        return false;
    }

    return process_copy_in(info, address, info->cbSize);
}

LONG WINAPI u32_SetScrollInfo(DWORD hWnd, LONG fnBar, const SCROLLINFO *lpsi, BOOL fRedraw)
{
    GuiCall call;
    SCROLLINFO info;
    LONG pos = 0;

    gui_gateway_enter(&call, GuiOpScrollBar);

    /* A SCROLLINFO of the wrong size is refused before anything is sent (Q32SBAR, size0). */
    if (user32_scroll_info_in(&info, lpsi)) {
        if ((DWORD) fnBar == SB_CTL) {
            uint32_t result = 0;

            if (control_window(&call, hWnd)) {
                (void) user32_send(&call, hWnd, SBM_SETSCROLLINFO, (uint32_t) fRedraw,
                                   (uint32_t) (uintptr_t) lpsi, &result);
            }
            pos = (LONG) result;
        } else {
            GuiScrollChange change = {info.fMask, info.nMin, info.nMax, info.nPage, info.nPos};

            pos = change_bar(&call, hWnd, (DWORD) fnBar, &change, fRedraw);
        }
    }

    gui_gateway_leave(&call);

    return pos;
}

BOOL WINAPI u32_GetScrollInfo(DWORD hWnd, LONG fnBar, SCROLLINFO *lpsi)
{
    GuiCall call;
    SCROLLINFO info;
    BOOL answered = FALSE;

    gui_gateway_enter(&call, (DWORD) fnBar == SB_CTL ? GuiOpScrollBar : GuiOpQuery);

    const GuiWindow *window = bar_window(&call, hWnd, (DWORD) fnBar, false);

    /* Whatever the window answers, the call answers TRUE (Q32SBAR, notbar). */
    if ((DWORD) fnBar == SB_CTL) {
        if (user32_scroll_info_in(&info, lpsi) && control_window(&call, hWnd)) {
            (void) user32_send(&call, hWnd, SBM_GETSCROLLINFO, 0, (uint32_t) (uintptr_t) lpsi,
                               NULL);
            answered = TRUE;
        }
    } else if (window != NULL && user32_scroll_info_in(&info, lpsi)) {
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
        if ((info.fMask & GUI_SIF_TRACKPOS) != 0 &&
            !user32_scroll_tracked(hWnd, (uint32_t) fnBar, &info.nTrackPos)) {
            info.nTrackPos = bar->track;
        }
        answered = process_copy_out(lpsi, &info, info.cbSize) ? TRUE : FALSE;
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

    if ((DWORD) nBar == SB_CTL) {
        if (control_window(&call, hWnd)) {
            old = (LONG) send_set_info(&call, hWnd, GUI_SIF_POS | USER32_ANSWER_OLD, 0, 0, nPos,
                                       bRedraw);
        }
    } else if (window != NULL) {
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

    gui_gateway_enter(&call, (DWORD) nBar == SB_CTL ? GuiOpScrollBar : GuiOpQuery);

    const GuiWindow *window = bar_window(&call, hWnd, (DWORD) nBar, false);

    if ((DWORD) nBar == SB_CTL) {
        uint32_t result = 0;

        if (control_window(&call, hWnd)) {
            (void) user32_send(&call, hWnd, SBM_GETPOS, 0, 0, &result);
        }
        pos = (LONG) result;
    } else if (window != NULL) {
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

    /* Whatever the window answers, the call answers TRUE (Q32SBAR, notbar). */
    if ((DWORD) nBar == SB_CTL) {
        if (control_window(&call, hWnd)) {
            (void) send_set_info(&call, hWnd, GUI_SIF_RANGE, nMinPos, nMaxPos, 0, bRedraw);
            set = TRUE;
        }
    } else if (bar_window(&call, hWnd, (DWORD) nBar, true) != NULL) {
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

    gui_gateway_enter(&call, (DWORD) nBar == SB_CTL ? GuiOpScrollBar : GuiOpQuery);

    const GuiWindow *window = bar_window(&call, hWnd, (DWORD) nBar, false);

    if ((DWORD) nBar == SB_CTL) {
        LONG min = 0;
        LONG max = 0;

        if (control_window(&call, hWnd)) {
            send_get_range(&call, hWnd, &min, &max);
            answered = process_copy_out(lpMinPos, &min, sizeof(min)) &&
                               process_copy_out(lpMaxPos, &max, sizeof(max))
                           ? TRUE
                           : FALSE;
        }
    } else if (window != NULL) {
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

    if (bar == SB_CTL) {
        if (control_window(&call, hWnd)) {
            user32_show_or_hide(&call, hWnd, bShow != FALSE);
            done = TRUE;
        }
    } else if (bar_window(&call, hWnd, bar, true) != NULL) {
        uint32_t bits = wBar == (LONG) SB_BOTH ? WS_VSCROLL | WS_HSCROLL : style_bit(bar);

        (void) user32_show_scroll_bars(&call, hWnd, bits, bShow != FALSE);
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

    if (wSBflags == SB_CTL && control_window(&call, hWnd)) {
        changed = enable_control(&call, hWnd, wArrows);
    }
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
    return gui_double_click_time();
}

/* The time double clicks are told by; 0 sets Windows 95's own 500 ms back (PROVISIONAL). */
BOOL WINAPI u32_SetDoubleClickTime(UINT uInterval)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpSettings);
    gui_set_double_click_time(uInterval != 0 ? uInterval : GUI_DOUBLE_CLICK_MS);
    gui_gateway_leave(&call);

    return TRUE;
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

bool user32_wheel_steps(uint32_t wparam, int32_t page, int32_t *steps_out)
{
    User32Desktop *state = user32_desktop();

    if ((wparam & (MK_SHIFT | MK_CONTROL)) != 0) {
        return false;
    }
    *steps_out = gui_wheel_steps(state->wheel_lines, page,
                                 gui_wheel_notches(&state->wheel_left, (int16_t) (wparam >> 16)));

    return true;
}
