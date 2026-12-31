/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "user32.h"

#include "gui_gdi.h"
#include "gui_paint.h"
#include "gui_scrollbar.h"
#include "libk.h"
#include "process.h"
#include "user32_internal.h"

/*
 * The SCROLLBAR system class: a scroll bar that is a window of its own, its
 * bar the window's SB_CTL one filling its client (ADR-136).
 *
 * - Every scroll bar call names it as SB_CTL and reaches it as an SBM_*
 *   message, which it answers as Windows 95 does (Q32SBAR, calls and sbm).
 * - Before it draws, it asks its parent WM_CTLCOLORSCROLLBAR, but for a bar of
 *   a class that a program made of this one, which has the frame's own track
 *   (asked of Windows 95, 2026-12-30: Visual Basic's bars). It lays its
 *   track in the brush answered: DefWindowProcA's halftone as a checkerboard
 *   in the DC's two colours, any other brush solid. Its loop draws a press
 *   with the brush last answered, asking nothing.
 * - Its arrows' state is drawn later, from WM_PAINT: SBM_ENABLE_ARROWS, and
 *   WM_ENABLE, which sends it, only invalidate.
 * - Both arrows disabled by SIF_DISABLENOSCROLL disable the window, when the
 *   change is drawn; arrows enabled again enable it.
 * - A press runs the bar's loop, which tells the parent WM_HSCROLL or
 *   WM_VSCROLL with the control in lParam; a bar with a tab stop takes the
 *   focus first, and its caret hides while the press is held.
 * - With the focus, the arrows, Page Up and Down, Home and End tell the
 *   parent the same, SB_ENDSCROLL when the key comes up, and a grey caret
 *   lies over the thumb.
 * - A size box draws the size grip's corner, and a press on it sizes the
 *   parent from that corner.
 */

#define SC_SIZE 0xF000U
#define WMSZ_BOTTOMRIGHT 8U
#define WS_TABSTOP 0x00010000U

static uint32_t pack(int32_t low, int32_t high)
{
    return ((uint32_t) low & 0xFFFFU) | ((uint32_t) high << 16);
}

static bool is_size_box(const GuiWindow *window)
{
    return (window->style & (SBS_SIZEBOX | SBS_SIZEGRIP)) != 0;
}

static bool is_vertical(const GuiWindow *window)
{
    return (window->style & SBS_VERT) != 0;
}

static int32_t length_of(const GuiWindow *window)
{
    return is_vertical(window) ? window->client.bottom - window->client.top
                               : window->client.right - window->client.left;
}

/*
 * The track the parent's brush asks for. The halftone's checkerboard is laid
 * from the DC's origin, its colours the DC's text and background (seen on
 * Windows 95 with the system's face and white alone; where a
 * press holds a page, the frame's held colours); a solid brush fills it
 * between two-pixel sides, and no brush gets the frame's own track (Q32SBAR,
 * brush_def, brush_red and brush_zero; a solid brush's held page is
 * PROVISIONAL). A system colour's number and one, which stands for a brush
 * elsewhere, is no brush here, and the highlight's own brush fills the track
 * from side to side (asked of Windows 95, 2026-12-30).
 */
static GuiTrack track_of(uint32_t brush, const GuiDc *dc, const GuiWindow *window)
{
    GuiTrack track = gui_paint_frame_track(window);
    GfxColor solid;

    if (brush == GUI_HALFTONE_BRUSH) {
        track.even = dc->text_color;
        track.odd = dc->background_color;
        track.origin_x = dc->origin_x;
        track.origin_y = dc->origin_y;
    } else if (brush > GUI_SYSTEM_COLORS && user32_brush_color(dc, brush, &solid)) {
        track.even = solid;
        track.odd = solid;
        track.sides = brush != gui_gdi_system_brush(GUI_COLOR_BTNHIGHLIGHT);
        track.held_even = solid ^ GFX_RGB(0xFF, 0xFF, 0xFF);
        track.held_odd = track.held_even;
    }

    return track;
}

/* The caret a bar with the focus has: the thumb inside its edges, two pixels in (Q32SBAR, h_caret).
 */
static void caret_place(const GuiWindow *window, int32_t *x_out, int32_t *y_out, int32_t *width_out,
                        int32_t *height_out)
{
    GuiScrollLayout layout = gui_scrollbar_layout(&window->scroll[GUI_SB_CTL], length_of(window));
    int32_t across = is_vertical(window) ? window->client.right - window->client.left
                                         : window->client.bottom - window->client.top;
    int32_t thumb_top = layout.has_thumb ? layout.thumb_top : layout.arrow;
    int32_t thumb_size = layout.has_thumb ? layout.thumb_size : 0;

    if (is_vertical(window)) {
        *x_out = 2;
        *y_out = thumb_top + 2;
        *width_out = across - 4;
        *height_out = thumb_size - 4;
    } else {
        *x_out = thumb_top + 2;
        *y_out = 2;
        *width_out = thumb_size - 4;
        *height_out = across - 4;
    }
}

static void move_caret(uint32_t hwnd)
{
    const GuiWindow *window = user32_window(hwnd);
    int32_t x;
    int32_t y;
    int32_t width;
    int32_t height;

    if (window == NULL || user32_desktop()->focus != hwnd || is_size_box(window)) {
        return;
    }
    caret_place(window, &x, &y, &width, &height);
    user32_caret_move(hwnd, x, y);
}

/*
 * The bar drawn in @p hdc. Asked, the parent names the track's brush; a
 * press held in the loop is drawn with the one it last named (Q32SBAR: no
 * WM_CTLCOLORSCROLLBAR while an arrow or a page is held).
 */
static void draw(const GuiCall *call, uint32_t hwnd, uint32_t hdc, bool ask)
{
    GuiWindow *window = user32_window(hwnd);
    uint32_t brush = window != NULL ? window->scroll_brush : 0;

    if (window == NULL) {
        return;
    }
    if (ask && !is_size_box(window) && window->parent != 0 &&
        window->class_atom == USER32_SCROLLBAR_ATOM) {
        brush = 0;
        user32_send(call, window->parent, WM_CTLCOLORSCROLLBAR, hdc, hwnd, &brush);
        window = user32_window(hwnd);
        if (window != NULL) {
            window->scroll_brush = brush;
        }
    }

    window = user32_window(hwnd);
    const GuiDc *dc = gui_dc_find(&user32_desktop()->dcs, hdc);
    GfxSurface *surface = user32_surface();

    if (window == NULL || dc == NULL || surface == NULL) {
        return;
    }

    GuiRegion visible;

    user32_visible(window, dc->clip, &visible);
    gui_region_intersect(&visible, window->client);
    user32_draw_begin(&visible);
    if (is_size_box(window)) {
        gui_paint_size_box(surface, &visible, window->client, (window->style & SBS_SIZEGRIP) != 0);
    } else {
        GuiBarLook look = {.rect = window->client,
                           .vertical = is_vertical(window),
                           .bar = window->scroll[GUI_SB_CTL],
                           .held = window->scroll_held_bar == GUI_SB_CTL ? window->scroll_held
                                                                         : GuiScrollPartNone,
                           .held_thumb_top = window->scroll_thumb_top,
                           .inactive = (window->style & WS_DISABLED) != 0,
                           .track = track_of(brush, dc, window)};

        gui_paint_bar(surface, &visible, &look);
    }
    user32_draw_end();
    move_caret(hwnd);
}

void user32_scrollbar_redraw(const GuiCall *call, uint32_t hwnd, bool ask)
{
    const GuiWindow *window = user32_window(hwnd);

    if (window == NULL || !gui_window_shown(&user32_desktop()->windows, window)) {
        return;
    }

    uint32_t hdc = user32_control_dc(call, hwnd);

    if (hdc != 0) {
        draw(call, hwnd, hdc, ask);
        user32_end_paint(call, hdc);
    }
}

static uint32_t on_paint(const GuiCall *call, uint32_t hwnd)
{
    PAINTSTRUCT paint;
    uint32_t hdc = user32_begin_paint(call, hwnd, &paint);

    if (hdc != 0) {
        draw(call, hwnd, hdc, true);
        user32_end_paint(call, hdc);
    }

    return 0;
}

/* A bar with an alignment style, or a size box with one, puts itself where the style says. */
static uint32_t on_create(const GuiCall *call, uint32_t hwnd)
{
    const GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        return 0;
    }

    RECT placed = gui_scrollbar_control_rect(window->style, window->window);

    if (!gui_rect_equal(placed, window->window)) {
        user32_place_window(call, hwnd, placed, SWP_NOZORDER | SWP_NOACTIVATE);
    }

    return 0;
}

static uint32_t on_focus(uint32_t hwnd, bool gained)
{
    const GuiWindow *window = user32_window(hwnd);
    int32_t x;
    int32_t y;
    int32_t width;
    int32_t height;

    if (window == NULL || is_size_box(window)) {
        return 0;
    }
    if (!gained) {
        user32_caret_destroy(hwnd);
        return 0;
    }

    caret_place(window, &x, &y, &width, &height);
    user32_caret_create(hwnd, width, height, GuiCaretGray);
    user32_caret_move(hwnd, x, y);

    return 0;
}

static uint32_t on_press(const GuiCall *call, uint32_t hwnd, uint32_t lparam)
{
    const GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        return 0;
    }

    POINT start = {window->client.left + (int16_t) (lparam & 0xFFFFU),
                   window->client.top + (int16_t) (lparam >> 16)};

    if (is_size_box(window)) {
        if (window->parent != 0) {
            user32_send(call, window->parent, WM_SYSCOMMAND, SC_SIZE | WMSZ_BOTTOMRIGHT,
                        pack(start.x, start.y), NULL);
        }
        return 0;
    }
    if ((window->style & WS_TABSTOP) != 0 && user32_desktop()->focus != hwnd) {
        user32_set_focus(call, hwnd);
    }

    /* Its caret is off the thumb while the press is held (Q32SBAR, h_heldpg and h_heldth). */
    bool hidden = user32_caret_hide_for_paint(hwnd);

    (void) user32_scroll_track_control(call, hwnd, start);
    if (hidden) {
        user32_caret_show_after_paint(hwnd);
    }

    return 0;
}

/* A key's press tells the parent its code, and its release SB_ENDSCROLL (Q32SBAR, keys_h). */
static uint32_t on_key(const GuiCall *call, uint32_t hwnd, uint32_t vk, bool down)
{
    const GuiWindow *window = user32_window(hwnd);
    uint32_t code;

    if (window == NULL || is_size_box(window) || window->parent == 0 ||
        !gui_scrollbar_key_code(vk, &code)) {
        return 0;
    }

    uint32_t message = is_vertical(window) ? WM_VSCROLL : WM_HSCROLL;

    user32_send(call, window->parent, message, down ? code : GUI_SB_ENDSCROLL, hwnd, NULL);

    return 0;
}

/*
 * Arrows both disabled, as SIF_DISABLENOSCROLL leaves them, disable the
 * window when a change is drawn; arrows enabled again enable it. A change
 * not drawn waits for the next that is (Q32SBAR, page_dns, all_quiet and
 * mask0).
 */
static void follow_arrows(const GuiCall *call, uint32_t hwnd)
{
    const GuiWindow *window = user32_window(hwnd);

    if (window == NULL || is_size_box(window)) {
        return;
    }

    bool both = window->scroll_wanted == GUI_ESB_DISABLE_BOTH;
    bool disabled = (window->style & WS_DISABLED) != 0;

    if (both != disabled) {
        (void) user32_enable_window(call, hwnd, !both);
    }
}

/* A change to the bar, drawn when asked; the answer is the new position. */
static int32_t change(const GuiCall *call, uint32_t hwnd, const GuiScrollChange *what, bool redraw)
{
    GuiWindow *window = user32_window(hwnd);
    gui_scroll_visibility_t visibility;

    if (window == NULL) {
        return 0;
    }

    /* What SIF_DISABLENOSCROLL asks of the arrows is wanted, and done through the window. */
    GuiScrollBar *bar = &window->scroll[GUI_SB_CTL];
    uint32_t arrows = bar->disabled;

    bar->disabled = window->scroll_wanted;

    int32_t pos = gui_scrollbar_set(bar, what, &visibility);

    window->scroll_wanted = bar->disabled;
    bar->disabled = arrows;
    if (redraw) {
        follow_arrows(call, hwnd);
        user32_scrollbar_redraw(call, hwnd, true);
    }

    return pos;
}

/*
 * The answer is the new position, or with USER32_ANSWER_OLD, which
 * SetScrollPos sends, the old one (Q32SBAR, calls_range).
 */
static uint32_t on_set_info(const GuiCall *call, uint32_t hwnd, uint32_t redraw, uint32_t address)
{
    const GuiWindow *window = user32_window(hwnd);
    SCROLLINFO info;

    if (window == NULL || !user32_scroll_info_in(&info, (const void *) (uintptr_t) address)) {
        return 0;
    }

    int32_t old = window->scroll[GUI_SB_CTL].pos;
    GuiScrollChange what = {info.fMask & ~USER32_ANSWER_OLD, info.nMin, info.nMax, info.nPage,
                            info.nPos};
    int32_t pos = change(call, hwnd, &what, redraw != 0);

    return (uint32_t) ((info.fMask & USER32_ANSWER_OLD) != 0 ? old : pos);
}

static uint32_t on_get_info(uint32_t hwnd, uint32_t address)
{
    const GuiWindow *window = user32_window(hwnd);
    SCROLLINFO info;

    if (window == NULL || !user32_scroll_info_in(&info, (const void *) (uintptr_t) address)) {
        return FALSE;
    }
    /* Asked for nothing, it answers nothing (Q32SBAR, getinfo0). */
    if ((info.fMask & (GUI_SIF_RANGE | GUI_SIF_PAGE | GUI_SIF_POS | GUI_SIF_TRACKPOS)) == 0) {
        return FALSE;
    }

    const GuiScrollBar *bar = &window->scroll[GUI_SB_CTL];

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
        !user32_scroll_tracked(hwnd, GUI_SB_CTL, &info.nTrackPos)) {
        info.nTrackPos = bar->track;
    }

    return process_copy_out((void *) (uintptr_t) address, &info, info.cbSize) ? TRUE : FALSE;
}

static uint32_t on_get_range(uint32_t hwnd, uint32_t low_address, uint32_t high_address)
{
    const GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        return 0;
    }

    LONG low = window->scroll[GUI_SB_CTL].min;
    LONG high = window->scroll[GUI_SB_CTL].max;

    if (low_address != 0) {
        (void) process_copy_out((void *) (uintptr_t) low_address, &low, sizeof(low));
    }
    if (high_address != 0) {
        (void) process_copy_out((void *) (uintptr_t) high_address, &high, sizeof(high));
    }

    /* Windows 95 answers the range in the result as well, as Win16 did (Q32SBAR, getrange). */
    return pack(low, high);
}

static uint32_t position(uint32_t hwnd)
{
    const GuiWindow *window = user32_window(hwnd);

    return window != NULL ? (uint32_t) window->scroll[GUI_SB_CTL].pos : 0;
}

uint32_t user32_scrollbar_procedure(const GuiCall *call, uint32_t hwnd, uint32_t message,
                                    uint32_t wparam, uint32_t lparam)
{
    switch (message) {
    case WM_CREATE:
        return on_create(call, hwnd);
    case WM_PAINT:
        return on_paint(call, hwnd);
    case WM_ERASEBKGND:
        return TRUE;
    case WM_NCHITTEST: {
        /* A size grip is its window's corner for sizing (Q32SBAR, grip_px; a size box is a client).
         */
        const GuiWindow *window = user32_window(hwnd);

        if (window != NULL && (window->style & SBS_SIZEGRIP) != 0) {
            return HTBOTTOMRIGHT;
        }
        return user32_def_window_proc(call, hwnd, message, wparam, lparam);
    }
    case WM_ENABLE: {
        /* The window's state becomes its arrows', through its own procedure (Q32SBAR, winenable).
         */
        uint32_t result = 0;

        (void) user32_send(call, hwnd, SBM_ENABLE_ARROWS, wparam != 0 ? 0 : GUI_ESB_DISABLE_BOTH, 0,
                           &result);
        return result;
    }
    case WM_GETDLGCODE:
        return DLGC_WANTARROWS;
    case WM_SETFOCUS:
        return on_focus(hwnd, true);
    case WM_KILLFOCUS:
        return on_focus(hwnd, false);
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
        return on_press(call, hwnd, lparam);
    case WM_KEYDOWN:
    case WM_KEYUP:
        return on_key(call, hwnd, wparam, message == WM_KEYDOWN);
    case SBM_SETPOS: {
        uint32_t old = position(hwnd);
        GuiScrollChange what = {GUI_SIF_POS, 0, 0, 0, (int32_t) wparam};

        (void) change(call, hwnd, &what, lparam != 0);
        return old;
    }
    case SBM_GETPOS:
        return position(hwnd);
    case SBM_SETRANGE:
    case SBM_SETRANGEREDRAW: {
        uint32_t old = position(hwnd);
        GuiScrollChange what = {GUI_SIF_RANGE, (int32_t) wparam, (int32_t) lparam, 0, 0};

        (void) change(call, hwnd, &what, message == SBM_SETRANGEREDRAW);
        return old;
    }
    case SBM_GETRANGE:
        return on_get_range(hwnd, wparam, lparam);
    case SBM_ENABLE_ARROWS: {
        /* Drawn from the next WM_PAINT, erased first (Q32SBAR, sbm and esb). */
        GuiWindow *window = user32_window(hwnd);

        if (window == NULL) {
            return FALSE;
        }
        window->scroll_wanted = wparam & GUI_ESB_DISABLE_BOTH;
        if (!gui_scrollbar_enable(&window->scroll[GUI_SB_CTL], wparam)) {
            return FALSE;
        }
        gui_lock();
        user32_invalidate_client(window, window->client, true, false);
        gui_unlock();
        return TRUE;
    }
    case SBM_SETSCROLLINFO:
        return on_set_info(call, hwnd, wparam, lparam);
    case SBM_GETSCROLLINFO:
        return on_get_info(hwnd, lparam);
    default:
        return user32_def_window_proc(call, hwnd, message, wparam, lparam);
    }
}
