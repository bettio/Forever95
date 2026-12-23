/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

/*
 * msctls_trackbar32, horizontal, its ticks below (ADR-407), as Display
 * Properties' Desktop area slider shows it (V1's DP04, its pixels, and
 * SHOTSDP's TBM_GETTHUMBRECT 8,2,19,23 and TBM_GETCHANNELRECT 8,9,79,13 on
 * an 87 by 24 control): a sunken channel 4 pixels high, a raised thumb 3
 * pixels less than the control high and pointing down, the ticks under it
 * where there is room. The parent's WM_CTLCOLORSTATIC brush is the
 * background. Each move is told as WM_HSCROLL, a drag's with TB_THUMBTRACK
 * and TB_THUMBPOSITION, and each ends with TB_ENDTRACK, but for the wheel's,
 * which is told once. Vertical bars, the
 * selection range and tooltips are not built (PROVISIONAL: nothing of ours
 * uses them).
 */

#include "comctl32.h"
#include "wheel.h"

#define TBM_GETPOS (WM_USER_TRACKBAR + 0)
#define TBM_GETRANGEMIN (WM_USER_TRACKBAR + 1)
#define TBM_GETRANGEMAX (WM_USER_TRACKBAR + 2)
#define TBM_GETTIC (WM_USER_TRACKBAR + 3)
#define TBM_SETTIC (WM_USER_TRACKBAR + 4)
#define TBM_SETPOS (WM_USER_TRACKBAR + 5)
#define TBM_SETRANGE (WM_USER_TRACKBAR + 6)
#define TBM_SETRANGEMIN (WM_USER_TRACKBAR + 7)
#define TBM_SETRANGEMAX (WM_USER_TRACKBAR + 8)
#define TBM_CLEARTICS (WM_USER_TRACKBAR + 9)
#define TBM_GETNUMTICS (WM_USER_TRACKBAR + 16)
#define TBM_SETTICFREQ (WM_USER_TRACKBAR + 20)
#define TBM_SETPAGESIZE (WM_USER_TRACKBAR + 21)
#define TBM_GETPAGESIZE (WM_USER_TRACKBAR + 22)
#define TBM_SETLINESIZE (WM_USER_TRACKBAR + 23)
#define TBM_GETLINESIZE (WM_USER_TRACKBAR + 24)
#define TBM_GETTHUMBRECT (WM_USER_TRACKBAR + 25)
#define TBM_GETCHANNELRECT (WM_USER_TRACKBAR + 26)
#define WM_USER_TRACKBAR 0x0400U
#define TBS_AUTOTICKS 0x0001U
#define TBS_NOTICKS 0x0010U
#define TB_LINEUP 0
#define TB_LINEDOWN 1
#define TB_PAGEUP 2
#define TB_PAGEDOWN 3
#define TB_THUMBPOSITION 4
#define TB_THUMBTRACK 5
#define TB_TOP 6
#define TB_BOTTOM 7
#define TB_ENDTRACK 8

#define WM_CREATE 0x0001U
#define WM_DESTROY 0x0002U
#define WM_SETFOCUS 0x0007U
#define WM_KILLFOCUS 0x0008U
#define WM_ENABLE 0x000AU
#define WM_PAINT 0x000FU
#define WM_ERASEBKGND 0x0014U
#define WM_GETDLGCODE 0x0087U
#define WM_KEYDOWN 0x0100U
#define WM_KEYUP 0x0101U
#define WM_HSCROLL 0x0114U
#define WM_CTLCOLORSTATIC 0x0138U
#define WM_MOUSEMOVE 0x0200U
#define WM_LBUTTONDOWN 0x0201U
#define WM_LBUTTONUP 0x0202U
#define DLGC_WANTARROWS 0x0001U
#define VK_PRIOR 0x21
#define VK_NEXT 0x22
#define VK_END 0x23
#define VK_HOME 0x24
#define VK_LEFT 0x25
#define VK_UP 0x26
#define VK_RIGHT 0x27
#define VK_DOWN 0x28

#define THUMB_TOP 2
#define THUMB_LESS 3
#define CHANNEL_HEIGHT 4
#define TICK_GAP 2
#define TICK_LENGTH 3

/* The thumb's point, a row at a time from the rectangle's bottom: where each colour falls. */
static const signed char point_rows[][6] = {
    /* white, light, face from, face to, grey, black: -1 where a row has none */
    {1, 2, 3, 7, 8, 9},    {2, 3, 4, 6, 7, 8},      {3, 4, 5, 5, 6, 7},
    {4, -1, -1, -1, 5, 6}, {-1, -1, -1, -1, -1, 5},
};

typedef struct
{
    HWND window;
    int min;
    int max;
    int position;
    int line;
    int page;
    BOOL dragging;
    int drag_offset;
    BOOL focused;
} Trackbar;

static Trackbar *bar_of(HWND window)
{
    return (Trackbar *) GetWindowLongA(window, 0);
}

static int thumb_length(const Trackbar *bar)
{
    RECT client;
    int length;

    GetClientRect(bar->window, &client);
    length = client.bottom - THUMB_LESS;

    return length > 8 ? length : 8;
}

static int thumb_width(const Trackbar *bar)
{
    return thumb_length(bar) / 2 + 1;
}

static RECT channel_rect(const Trackbar *bar)
{
    RECT client;
    RECT channel;
    int inset = thumb_width(bar) / 2 + 3;

    GetClientRect(bar->window, &client);
    channel.left = inset;
    channel.right = client.right - inset;
    channel.top = THUMB_TOP + thumb_length(bar) / 3;
    channel.bottom = channel.top + CHANNEL_HEIGHT;

    return channel;
}

static RECT thumb_rect(const Trackbar *bar)
{
    RECT channel = channel_rect(bar);
    RECT thumb;
    int travel = channel.right - channel.left - thumb_width(bar);
    int span = bar->max - bar->min;

    thumb.left = channel.left + (span > 0 ? (bar->position - bar->min) * travel / span : 0);
    thumb.right = thumb.left + thumb_width(bar);
    thumb.top = THUMB_TOP;
    thumb.bottom = THUMB_TOP + thumb_length(bar);

    return thumb;
}

static int clamped(const Trackbar *bar, int position)
{
    if (position < bar->min) {
        return bar->min;
    }

    return position > bar->max ? bar->max : position;
}

static void tell(const Trackbar *bar, int code, int position)
{
    SendMessageA(GetParent(bar->window), WM_HSCROLL, (WPARAM) (((DWORD) position << 16) | code),
                 (LPARAM) bar->window);
}

static void move_to(Trackbar *bar, int position)
{
    position = clamped(bar, position);
    if (position != bar->position) {
        bar->position = position;
        InvalidateRect(bar->window, 0, FALSE);
    }
}

static void draw_thumb(HDC dc, const RECT *thumb, int rows)
{
    int x = thumb->left;
    int right = thumb->right - 1;
    int body_bottom = thumb->bottom - rows;

    comctl32_fill(dc, x + 2, THUMB_TOP + 2, right - 1, body_bottom, COLOR_3DFACE);
    comctl32_fill(dc, x, THUMB_TOP, right, THUMB_TOP + 1, COLOR_3DHILIGHT);
    comctl32_fill(dc, x, THUMB_TOP, x + 1, body_bottom, COLOR_3DHILIGHT);
    comctl32_fill(dc, x + 1, THUMB_TOP + 1, right - 1, THUMB_TOP + 2, COLOR_3DLIGHT);
    comctl32_fill(dc, x + 1, THUMB_TOP + 1, x + 2, body_bottom, COLOR_3DLIGHT);
    comctl32_fill(dc, right - 1, THUMB_TOP + 1, right, body_bottom, COLOR_3DSHADOW);
    comctl32_fill(dc, right, THUMB_TOP, right + 1, body_bottom, COLOR_3DDKSHADOW);
    for (int row = 0; row < rows; row++) {
        const signed char *at = point_rows[row];
        int y = body_bottom + row;

        if (at[2] >= 0) {
            comctl32_fill(dc, x + at[2], y, x + at[3] + 1, y + 1, COLOR_3DFACE);
        }
        if (at[0] >= 0) {
            comctl32_fill(dc, x + at[0], y, x + at[0] + 1, y + 1, COLOR_3DHILIGHT);
        }
        if (at[1] >= 0) {
            comctl32_fill(dc, x + at[1], y, x + at[1] + 1, y + 1, COLOR_3DLIGHT);
        }
        if (at[4] >= 0) {
            comctl32_fill(dc, x + at[4], y, x + at[4] + 1, y + 1, COLOR_3DSHADOW);
        }
        comctl32_fill(dc, x + at[5], y, x + at[5] + 1, y + 1, COLOR_3DDKSHADOW);
    }
}

static void paint(Trackbar *bar)
{
    PAINTSTRUCT ps;
    RECT client;
    HDC dc = BeginPaint(bar->window, &ps);
    HBRUSH background = (HBRUSH) SendMessageA(GetParent(bar->window), WM_CTLCOLORSTATIC,
                                              (WPARAM) dc, (LPARAM) bar->window);
    RECT channel = channel_rect(bar);
    RECT thumb = thumb_rect(bar);
    RECT edge = {channel.left, channel.top, channel.right + 1, channel.bottom};
    RECT inner = {channel.left + 1, channel.top + 1, channel.right, channel.bottom - 1};
    LONG style = GetWindowLongA(bar->window, -16);
    int rows = sizeof(point_rows) / sizeof(point_rows[0]);

    GetClientRect(bar->window, &client);
    FillRect(dc, &client, background != 0 ? background : GetSysColorBrush(COLOR_3DFACE));
    comctl32_frame(dc, &edge, COLOR_3DSHADOW, COLOR_3DHILIGHT);
    comctl32_frame(dc, &inner, COLOR_3DDKSHADOW, COLOR_3DLIGHT);

    /* The ticks, one a position with TBS_AUTOTICKS, else the ends, where the control has room. */
    if ((style & TBS_NOTICKS) == 0) {
        int tick_top = thumb.bottom + TICK_GAP;
        int span = bar->max - bar->min;
        int travel = channel.right - channel.left - thumb_width(bar);
        int step = (style & TBS_AUTOTICKS) != 0 ? 1 : (span > 0 ? span : 1);

        for (int at = 0; span > 0 && tick_top < client.bottom && at <= span; at += step) {
            int x = channel.left + thumb_width(bar) / 2 + at * travel / span;

            comctl32_fill(dc, x, tick_top, x + 1, tick_top + TICK_LENGTH, COLOR_BTNTEXT);
        }
    }
    draw_thumb(dc, &thumb, rows);
    if (bar->focused) {
        DrawFocusRect(dc, &client);
    }
    EndPaint(bar->window, &ps);
}

static int position_at(const Trackbar *bar, int x)
{
    RECT channel = channel_rect(bar);
    int travel = channel.right - channel.left - thumb_width(bar);
    int span = bar->max - bar->min;

    if (travel <= 0 || span <= 0) {
        return bar->min;
    }

    return clamped(bar, bar->min + ((x - channel.left) * span + travel / 2) / travel);
}

static void key(Trackbar *bar, WPARAM virtual_key)
{
    int code = -1;
    int position = bar->position;

    switch (virtual_key) {
    case VK_LEFT:
    case VK_UP:
        code = TB_LINEUP;
        position -= bar->line;
        break;
    case VK_RIGHT:
    case VK_DOWN:
        code = TB_LINEDOWN;
        position += bar->line;
        break;
    case VK_PRIOR:
        code = TB_PAGEUP;
        position -= bar->page;
        break;
    case VK_NEXT:
        code = TB_PAGEDOWN;
        position += bar->page;
        break;
    case VK_HOME:
        code = TB_TOP;
        position = bar->min;
        break;
    case VK_END:
        code = TB_BOTTOM;
        position = bar->max;
        break;
    }
    if (code >= 0) {
        move_to(bar, position);
        tell(bar, code, 0);
    }
}

static void press(Trackbar *bar, int x, int y)
{
    RECT thumb = thumb_rect(bar);

    if ((GetWindowLongA(bar->window, -16) & 0x00010000L) != 0) {
        SetFocus(bar->window);
    }
    if (x >= thumb.left && x < thumb.right && y >= thumb.top && y < thumb.bottom) {
        bar->dragging = TRUE;
        bar->drag_offset = x - thumb.left;
        SetCapture(bar->window);
        return;
    }
    if (x < thumb.left) {
        move_to(bar, bar->position - bar->page);
        tell(bar, TB_PAGEUP, 0);
    } else {
        move_to(bar, bar->position + bar->page);
        tell(bar, TB_PAGEDOWN, 0);
    }
    tell(bar, TB_ENDTRACK, 0);
}

/*
 * The wheel moves the thumb a position a notch, to the lower end away from the
 * hand, and tells where it went as a thumb let go there does; 1 is the answer
 * whatever moved (PROVISIONAL).
 * Introduced in Windows NT 4.0; not in Windows 95.
 */
static LRESULT turn(Trackbar *bar, WPARAM wparam, LPARAM lparam)
{
    static int left;
    int before = bar->position;

    if (wheel_is_the_parents(wparam)) {
        return DefWindowProcA(bar->window, WM_MOUSEWHEEL, wparam, lparam);
    }
    move_to(bar, bar->position + wheel_notches(wparam, &left));
    if (bar->position != before) {
        tell(bar, TB_THUMBPOSITION, bar->position);
    }

    return 1;
}

static LRESULT range_message(Trackbar *bar, UINT message, WPARAM wparam, LPARAM lparam)
{
    switch (message) {
    case TBM_GETPOS:
        return bar->position;
    case TBM_GETRANGEMIN:
        return bar->min;
    case TBM_GETRANGEMAX:
        return bar->max;
    case TBM_SETPOS:
        bar->position = clamped(bar, (int) lparam);
        if (wparam != 0) {
            InvalidateRect(bar->window, 0, FALSE);
        }
        return 0;
    case TBM_SETRANGE:
        bar->min = (short) LOWORD(lparam);
        bar->max = (short) HIWORD(lparam);
        bar->position = clamped(bar, bar->position);
        if (wparam != 0) {
            InvalidateRect(bar->window, 0, FALSE);
        }
        return 0;
    case TBM_SETRANGEMIN:
        bar->min = (int) lparam;
        bar->position = clamped(bar, bar->position);
        return 0;
    case TBM_SETRANGEMAX:
        bar->max = (int) lparam;
        bar->position = clamped(bar, bar->position);
        return 0;
    case TBM_GETNUMTICS:
        return (GetWindowLongA(bar->window, -16) & TBS_AUTOTICKS) != 0 ? bar->max - bar->min + 1
                                                                       : 2;
    case TBM_SETPAGESIZE: {
        int was = bar->page;

        bar->page = (int) lparam;
        return was;
    }
    case TBM_GETPAGESIZE:
        return bar->page;
    case TBM_SETLINESIZE: {
        int was = bar->line;

        bar->line = (int) lparam;
        return was;
    }
    case TBM_GETLINESIZE:
        return bar->line;
    case TBM_GETTHUMBRECT:
        if (lparam != 0) {
            *(RECT *) lparam = thumb_rect(bar);
        }
        return 0;
    case TBM_GETCHANNELRECT:
        if (lparam != 0) {
            *(RECT *) lparam = channel_rect(bar);
        }
        return 0;
    }

    return 0;
}

static LRESULT WINAPI trackbar_procedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    Trackbar *bar = bar_of(window);

    if (message == WM_CREATE) {
        bar = (Trackbar *) comctl32_alloc(sizeof(Trackbar));
        if (bar == 0) {
            return -1;
        }
        bar->window = window;
        bar->max = 100;
        bar->line = 1;
        bar->page = 20;
        SetWindowLongA(window, 0, (LONG) bar);
        return 0;
    }
    if (bar == 0) {
        return DefWindowProcA(window, message, wparam, lparam);
    }
    if (message >= TBM_GETPOS && message <= TBM_GETCHANNELRECT) {
        return range_message(bar, message, wparam, lparam);
    }

    switch (message) {
    case WM_DESTROY:
        SetWindowLongA(window, 0, 0);
        comctl32_free(bar);
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT:
        paint(bar);
        return 0;
    case WM_ENABLE:
        InvalidateRect(window, 0, FALSE);
        return 0;
    case WM_SETFOCUS:
    case WM_KILLFOCUS:
        bar->focused = message == WM_SETFOCUS;
        InvalidateRect(window, 0, FALSE);
        return 0;
    case WM_GETDLGCODE:
        return DLGC_WANTARROWS;
    case WM_KEYDOWN:
        key(bar, wparam);
        return 0;
    case WM_KEYUP:
        if (wparam >= VK_PRIOR && wparam <= VK_DOWN) {
            tell(bar, TB_ENDTRACK, 0);
        }
        return 0;
    case WM_MOUSEWHEEL:
        return turn(bar, wparam, lparam);
    case WM_LBUTTONDOWN:
        press(bar, (short) LOWORD(lparam), (short) HIWORD(lparam));
        return 0;
    case WM_MOUSEMOVE:
        if (bar->dragging) {
            /* Where the thumb's left edge would be, held where it was taken. */
            int position = position_at(bar, (short) LOWORD(lparam) - bar->drag_offset);

            if (position != bar->position) {
                move_to(bar, position);
                tell(bar, TB_THUMBTRACK, position);
            }
        }
        return 0;
    case WM_LBUTTONUP:
        if (bar->dragging) {
            bar->dragging = FALSE;
            ReleaseCapture();
            tell(bar, TB_THUMBPOSITION, bar->position);
            tell(bar, TB_ENDTRACK, 0);
        }
        return 0;
    }

    return DefWindowProcA(window, message, wparam, lparam);
}

BOOL comctl32_register_trackbar(void)
{
    WNDCLASSA trackbar_class;

    for (unsigned long at = 0; at < sizeof(trackbar_class); at++) {
        ((char *) &trackbar_class)[at] = 0;
    }
    trackbar_class.style = CS_GLOBALCLASS;
    trackbar_class.lpfnWndProc = trackbar_procedure;
    trackbar_class.cbWndExtra = sizeof(LONG);
    trackbar_class.hInstance = comctl32_instance;
    trackbar_class.hCursor = LoadCursorA(0, IDC_ARROW);
    trackbar_class.lpszClassName = "msctls_trackbar32";

    return RegisterClassA(&trackbar_class) != 0;
}
