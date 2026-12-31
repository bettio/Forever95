/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gui_frame.h"

#include "gui_screen.h"

#include <stdbool.h>

#include "gui_scrollbar.h"
#include "libk.h"

#define WS_DLGFRAME 0x00400000U

uint32_t gui_frame_top_level_style(uint32_t style)
{
    if ((style & (WS_POPUP | WS_CHILD)) == 0) {
        style |= WS_CAPTION;
    }

    return style;
}

uint32_t gui_frame_ex_style(uint32_t style, uint32_t ex_style)
{
    ex_style &= ~WS_EX_WINDOWEDGE;

    return gui_frame_has_window_edge(style, ex_style) ? ex_style | WS_EX_WINDOWEDGE : ex_style;
}

/*
 * A minimized window is a caption alone, 160x24 (SM_CXMINIMIZED,
 * SM_CYMINIMIZED): a dialog's frame round it, no sizing border and no bars
 * (PROVISIONAL: Q41MDIB measured its size, no pixels of it).
 */
uint32_t gui_frame_shown_style(uint32_t style)
{
    if ((style & WS_MINIMIZE) != 0) {
        style &= ~(WS_THICKFRAME | WS_VSCROLL | WS_HSCROLL);
    }

    return style;
}

bool gui_frame_has_window_edge(uint32_t style, uint32_t ex_style)
{
    if ((ex_style & (WS_EX_WINDOWEDGE | WS_EX_DLGMODALFRAME)) != 0) {
        return true;
    }

    return (ex_style & WS_EX_STATICEDGE) == 0 && (style & (WS_DLGFRAME | WS_THICKFRAME)) != 0;
}

bool gui_frame_has_border(uint32_t style, uint32_t ex_style)
{
    return (style & (WS_BORDER | WS_DLGFRAME)) != 0 || (ex_style & WS_EX_DLGMODALFRAME) != 0;
}

int32_t gui_frame_width(uint32_t style, uint32_t ex_style)
{
    int32_t width = 0;

    style = gui_frame_shown_style(style);
    if (gui_frame_has_window_edge(style, ex_style)) {
        width += GUI_FRAME_WINDOW_EDGE;
    } else if ((ex_style & WS_EX_STATICEDGE) != 0) {
        width += GUI_FRAME_STATIC_EDGE;
    }
    if ((style & WS_THICKFRAME) != 0) {
        width += GUI_FRAME_SIZING;
    }
    if (gui_frame_has_border(style, ex_style)) {
        width += GUI_FRAME_BORDER;
    }

    return width;
}

bool gui_frame_is_small_caption(uint32_t style, uint32_t ex_style)
{
    return (style & WS_CAPTION) == WS_CAPTION && (ex_style & WS_EX_TOOLWINDOW) != 0;
}

int32_t gui_frame_caption_height(uint32_t style, uint32_t ex_style)
{
    if ((style & WS_CAPTION) != WS_CAPTION) {
        return 0;
    }

    return gui_frame_is_small_caption(style, ex_style) ? GUI_FRAME_SMALL_CAPTION
                                                       : GUI_FRAME_CAPTION;
}

int32_t gui_frame_caption_bar(uint32_t style, uint32_t ex_style)
{
    if ((style & WS_CAPTION) != WS_CAPTION) {
        return 0;
    }

    return gui_frame_is_small_caption(style, ex_style) ? GUI_FRAME_SMALL_CAPTION_BAR
                                                       : GUI_FRAME_CAPTION_BAR;
}

RECT gui_frame_client(uint32_t style, uint32_t ex_style, RECT window)
{
    /* A minimized window has no client: WM_SIZE tells 0,0 and WM_MOVE its corner (Q41MDIB, mintop).
     */
    if ((style & WS_MINIMIZE) != 0) {
        RECT none = {window.left, window.top, window.left, window.top};

        return none;
    }

    int32_t frame = gui_frame_width(style, ex_style);
    RECT client = {
        window.left + frame,
        window.top + frame + gui_frame_caption_height(style, ex_style),
        window.right - frame,
        window.bottom - frame,
    };

    if (client.right < client.left) {
        client.right = client.left;
    }
    if (client.bottom < client.top) {
        client.bottom = client.top;
    }

    return client;
}

static RECT inset(RECT rect, int32_t by)
{
    rect.left += by;
    rect.top += by;
    rect.right -= by;
    rect.bottom -= by;
    if (rect.right < rect.left) {
        rect.right = rect.left;
    }
    if (rect.bottom < rect.top) {
        rect.bottom = rect.top;
    }

    return rect;
}

RECT gui_frame_client_ex(uint32_t style, uint32_t ex_style, RECT window)
{
    RECT client = gui_frame_client(style, ex_style, window);

    if ((ex_style & WS_EX_CLIENTEDGE) != 0) {
        client = inset(client, GUI_FRAME_CLIENT_EDGE);
    }

    return client;
}

RECT gui_frame_default_window(uint32_t nth, RECT work_area)
{
    int32_t work_height = work_area.bottom - work_area.top;
    uint32_t places =
        work_height < gui_screen_height() ? GUI_DEFAULT_PLACES_SHORT : GUI_DEFAULT_PLACES_WHOLE;
    int32_t offset = (int32_t) (nth % places) * GUI_DEFAULT_CASCADE;
    int32_t width = gui_screen_width() * 3 / 4;
    int32_t height = work_height * 3 / 4 - GUI_DEFAULT_HEIGHT_LESS;
    RECT window = {offset, offset, offset + width, offset + height};

    return window;
}

MINMAXINFO gui_frame_minmax(uint32_t style, uint32_t ex_style, RECT work_area)
{
    int32_t frame = gui_frame_width(style & ~WS_MINIMIZE, ex_style);
    MINMAXINFO limits = {
        .ptMaxSize = {work_area.right - work_area.left + 2 * frame,
                      work_area.bottom - work_area.top + 2 * frame},
        .ptMaxPosition = {work_area.left - frame, work_area.top - frame},
        .ptMinTrackSize = {GUI_MINMAX_MIN_TRACK_WIDTH, GUI_MINMAX_MIN_TRACK_HEIGHT},
        .ptMaxTrackSize = {gui_screen_width() + GUI_MINMAX_MAX_TRACK_MORE,
                           gui_screen_height() + GUI_MINMAX_MAX_TRACK_MORE},
    };

    return limits;
}

static bool has_caption(uint32_t style)
{
    return (style & WS_CAPTION) == WS_CAPTION;
}

static bool has_close(uint32_t style)
{
    return has_caption(style) && (style & WS_SYSMENU) != 0;
}

static bool has_min_max(uint32_t style)
{
    return has_close(style) && (style & (WS_MINIMIZEBOX | WS_MAXIMIZEBOX)) != 0;
}

static RECT button_left_of(int32_t right, int32_t top)
{
    RECT button = {right - GUI_CAPTION_BUTTON_WIDTH, top, right, top + GUI_CAPTION_BUTTON_HEIGHT};

    return button;
}

/*
 * WS_EX_CONTEXTHELP's "?" button, left of the close box where a maximize
 * button would be (Notepad's Find box, run 3's N08; the folder box, run 9's
 * BF01). Windows documents it with neither a minimize nor a maximize box,
 * and a small caption has none (PROVISIONAL: neither measured).
 */
static bool has_help(uint32_t ex_style)
{
    return (ex_style & WS_EX_CONTEXTHELP) != 0;
}

GuiCaptionButtons gui_frame_caption_buttons(uint32_t style, uint32_t ex_style, RECT window)
{
    GuiCaptionButtons buttons;

    style = gui_frame_shown_style(style);

    int32_t frame = gui_frame_width(style, ex_style);
    int32_t width = window.right - window.left;
    int32_t top = frame + GUI_CAPTION_BUTTON_INSET;
    int32_t right = width - frame - GUI_CAPTION_BUTTON_INSET;

    memset(&buttons, 0, sizeof(buttons));
    if (!has_close(style)) {
        return buttons;
    }
    if (gui_frame_is_small_caption(style, ex_style)) {
        RECT close = {right - GUI_SMALL_CAPTION_BUTTON, top, right, top + GUI_SMALL_CAPTION_BUTTON};

        buttons.close = close;
        return buttons;
    }

    buttons.close = button_left_of(right, top);
    if (has_min_max(style)) {
        buttons.maximize = button_left_of(buttons.close.left - GUI_CAPTION_BUTTON_INSET, top);
        buttons.minimize = button_left_of(buttons.maximize.left, top);
    } else if (has_help(ex_style)) {
        buttons.help = button_left_of(buttons.close.left - GUI_CAPTION_BUTTON_INSET, top);
    }

    return buttons;
}

bool gui_frame_has_icon(uint32_t style, uint32_t ex_style)
{
    return has_close(style) && (ex_style & (WS_EX_DLGMODALFRAME | WS_EX_TOOLWINDOW)) == 0;
}

static bool holds(RECT rect, int32_t x, int32_t y)
{
    return x >= rect.left && x < rect.right && y >= rect.top && y < rect.bottom;
}

/*
 * Which edge or corner of a sizing frame, from how near each edge the point
 * is: as near as the frame and the caption's bar, a small one's too
 * (PROVISIONAL for a tool window).
 */
static uint32_t sizing_hit(RECT window, int32_t frame, int32_t bar, int32_t x, int32_t y)
{
    int32_t corner = frame + bar;
    bool near_left = x < window.left + corner;
    bool near_right = x >= window.right - corner;
    bool near_top = y < window.top + corner;
    bool near_bottom = y >= window.bottom - corner;

    if (y < window.top + frame) {
        return near_left ? HTTOPLEFT : near_right ? HTTOPRIGHT : HTTOP;
    }
    if (y >= window.bottom - frame) {
        return near_left ? HTBOTTOMLEFT : near_right ? HTBOTTOMRIGHT : HTBOTTOM;
    }
    if (x < window.left + frame) {
        return near_top ? HTTOPLEFT : near_bottom ? HTBOTTOMLEFT : HTLEFT;
    }

    return near_top ? HTTOPRIGHT : near_bottom ? HTBOTTOMRIGHT : HTRIGHT;
}

/* Counted from the frame inwards, each zone as wide as SM_CXSIZE. */
static uint32_t caption_hit(uint32_t style, uint32_t ex_style, RECT window, int32_t frame,
                            int32_t x)
{
    int32_t from_right = window.right - frame - x;

    if (!has_close(style)) {
        return HTCAPTION;
    }
    if (gui_frame_is_small_caption(style, ex_style)) {
        return from_right <= GUI_SMALL_CAPTION_ZONE ? HTCLOSE : HTCAPTION;
    }
    if (gui_frame_has_icon(style, ex_style) && x < window.left + frame + GUI_CAPTION_ZONE) {
        return HTSYSMENU;
    }
    if (from_right <= GUI_CAPTION_ZONE) {
        return HTCLOSE;
    }
    if (has_min_max(style) && from_right <= 2 * GUI_CAPTION_ZONE) {
        return HTMAXBUTTON;
    }
    if (!has_min_max(style) && has_help(ex_style) && from_right <= 2 * GUI_CAPTION_ZONE) {
        return HTHELP;
    }
    if (has_min_max(style) && from_right <= 3 * GUI_CAPTION_ZONE) {
        return HTMINBUTTON;
    }

    return HTCAPTION;
}

/*
 * The bars beside the client: anywhere on one is its HT code, and the box
 * where both meet is a sizing corner on a window that can be sized
 * (Q23SCROL). On any other it is a size box that sizes nothing, as Windows 95
 * answers for each kind of frame.
 */
static uint32_t scroll_hit(uint32_t style, RECT client, int32_t x, int32_t y)
{
    bool right_of = x >= client.right && x < client.right + GUI_SCROLL_SIZE;
    bool below = y >= client.bottom && y < client.bottom + GUI_SCROLL_SIZE;

    if ((style & WS_VSCROLL) != 0 && right_of && y >= client.top && y < client.bottom) {
        return HTVSCROLL;
    }
    if ((style & WS_HSCROLL) != 0 && below && x >= client.left && x < client.right) {
        return HTHSCROLL;
    }
    if ((style & (WS_VSCROLL | WS_HSCROLL)) == (WS_VSCROLL | WS_HSCROLL) && right_of && below) {
        return (style & WS_THICKFRAME) != 0 ? HTBOTTOMRIGHT : HTGROWBOX;
    }

    return HTBORDER;
}

uint32_t gui_frame_hit_test(uint32_t style, uint32_t ex_style, RECT window, RECT client, int32_t x,
                            int32_t y)
{
    bool minimized = (style & WS_MINIMIZE) != 0;

    style = gui_frame_shown_style(style);

    int32_t frame = gui_frame_width(style, ex_style);

    if (!holds(window, x, y)) {
        return HTNOWHERE;
    }
    if (holds(client, x, y)) {
        return HTCLIENT;
    }

    RECT inside = {window.left + frame, window.top + frame, window.right - frame,
                   window.bottom - frame};

    if (!holds(inside, x, y)) {
        int32_t bar = gui_frame_is_small_caption(style, ex_style) ? GUI_FRAME_SMALL_CAPTION_BAR
                                                                  : GUI_FRAME_CAPTION_BAR;

        return (style & WS_THICKFRAME) != 0 ? sizing_hit(window, frame, bar, x, y) : HTBORDER;
    }
    /* All of a minimized window inside its frame is its caption (Q41MDIB, icon_click: hit=2). */
    if (has_caption(style) && (minimized || y < client.top)) {
        return caption_hit(style, ex_style, window, frame, x);
    }

    return scroll_hit(style, client, x, y);
}
