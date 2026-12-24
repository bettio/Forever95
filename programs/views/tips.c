/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

/*
 * tooltips_class32 as the taskbar showed it (run 9's SHOTSA2, pictures A21
 * to A23): a topmost tool window owned by nobody, 0x94800000 / 0x88, with a
 * one-pixel black frame, the info colours, and its text 3 pixels in and 2
 * down, so a capital's ink is at (+4, +4); as wide as the text and 6 more,
 * 17 high. It is placed with its left at a point and its bottom on a tool's
 * top, pushed left to end at 639 (SA2:7, 38, 70). Which tool and when are
 * its owner's to say.
 */

#include "views.h"

#define TIP_STYLE 0x84800000UL
#define TIP_EX_STYLE 0x00000088UL
/* A window's own tip, under its owner's topmost peers: a tool window only (SHOTSW14 W29). */
#define TIP_OWNED_EX_STYLE 0x00000080UL
#define TIP_TEXT 128
#define TIP_HEIGHT 17
#define TIP_EXTRA_WIDTH 6
#define TIP_TEXT_X 2
#define TIP_TEXT_Y 1
#define SCREEN_WIDTH_METRIC 0

#define COLOR_INFOTEXT 23
#define COLOR_INFOBK 24
#define SWP_SHOWWINDOW 0x0040U

static int text_length(const char *text)
{
    int length = 0;

    while (text[length] != '\0') {
        length++;
    }

    return length;
}

static LRESULT WINAPI tip_procedure(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_PAINT) {
        PAINTSTRUCT paint;
        HDC dc = BeginPaint(hwnd, &paint);
        RECT inside;
        HGDIOBJ old = SelectObject(dc, GetStockObject(DEFAULT_GUI_FONT));
        /* Each tip's text is its window's own, so tips on several threads share nothing. */
        char tip_text[TIP_TEXT];

        GetWindowTextA(hwnd, tip_text, TIP_TEXT);

        GetClientRect(hwnd, &inside);
        FillRect(dc, &inside, GetSysColorBrush(COLOR_INFOBK));
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, GetSysColor(COLOR_INFOTEXT));
        TextOutA(dc, TIP_TEXT_X, TIP_TEXT_Y, tip_text, text_length(tip_text));
        SelectObject(dc, old);
        EndPaint(hwnd, &paint);
        return 0;
    }

    return DefWindowProcA(hwnd, message, wparam, lparam);
}

BOOL views_register_tips(HINSTANCE instance)
{
    WNDCLASSA window_class;
    char *fill = (char *) &window_class;

    for (unsigned index = 0; index < sizeof(window_class); index++) {
        fill[index] = 0;
    }
    window_class.lpfnWndProc = tip_procedure;
    window_class.hInstance = instance;
    window_class.hCursor = LoadCursorA(0, IDC_ARROW);
    window_class.lpszClassName = "tooltips_class32";

    return RegisterClassA(&window_class) != 0;
}

HWND tips_make(HINSTANCE instance, HWND owner)
{
    return CreateWindowExA(owner != 0 ? TIP_OWNED_EX_STYLE : TIP_EX_STYLE, "tooltips_class32", "",
                           TIP_STYLE, 0, 0, 0, 0, owner, 0, instance, 0);
}

/* A tip ends a pixel short of the screen's right edge at most, at 639 of 640 (SW14:90-91). */
static int inside(int x, int width)
{
    int most = GetSystemMetrics(SCREEN_WIDTH_METRIC) - 1 - width;

    return x > most ? most : x;
}

/* Where a tip goes as it shows: over every window, unless a window owns it. */
static HWND tip_place(HWND tip)
{
    return GetWindow(tip, GW_OWNER) != 0 ? HWND_TOP : HWND_TOPMOST;
}

void tips_show(HWND tip, const char *text, int x, int tool_top)
{
    HDC dc = GetDC(tip);
    HGDIOBJ old = SelectObject(dc, GetStockObject(DEFAULT_GUI_FONT));
    int length = text_length(text);
    SIZE size;
    int width;

    SetWindowTextA(tip, text);
    size.cx = 0;
    size.cy = 0;
    GetTextExtentPoint32A(dc, text, length < TIP_TEXT ? length : TIP_TEXT - 1, &size);
    SelectObject(dc, old);
    ReleaseDC(tip, dc);

    width = (int) size.cx + TIP_EXTRA_WIDTH;
    x = inside(x, width);
    SetWindowPos(tip, tip_place(tip), x, tool_top - TIP_HEIGHT, width, TIP_HEIGHT,
                 SWP_NOACTIVATE | SWP_SHOWWINDOW);
    InvalidateRect(tip, 0, TRUE);
}

/*
 * A toolbar's tip, 17 high and the text and 6 wide, its top left where it is
 * put, pulled in to end at 639 at the screen's edge (SW14:90-91, 153-154).
 */
/* The tip given @p text, and how wide its text is. */
static int text_width_of(HWND tip, const char *text)
{
    HDC dc = GetDC(tip);
    HGDIOBJ old = SelectObject(dc, GetStockObject(DEFAULT_GUI_FONT));
    int length = text_length(text);
    SIZE size;

    SetWindowTextA(tip, text);
    size.cx = 0;
    size.cy = 0;
    GetTextExtentPoint32A(dc, text, length < TIP_TEXT ? length : TIP_TEXT - 1, &size);
    SelectObject(dc, old);
    ReleaseDC(tip, dc);

    return (int) size.cx;
}

static void show_at(HWND tip, int x, int top, int width)
{
    x = inside(x, width);
    SetWindowPos(tip, tip_place(tip), x, top, width, TIP_HEIGHT, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    InvalidateRect(tip, 0, TRUE);
}

void tips_show_below(HWND tip, const char *text, int x, int top)
{
    show_at(tip, x, top, text_width_of(tip, text) + TIP_EXTRA_WIDTH);
}

/*
 * Under the address box, 92 to 284, "Go to a different folder" came 111 wide
 * at 134: half of its text and 3 left of the middle (SHOTSW14 b00;
 * PROVISIONAL, one tip measured).
 */
void tips_show_centred(HWND tip, const char *text, int centre, int top)
{
    int width = text_width_of(tip, text);

    show_at(tip, centre - (width + 3) / 2, top, width + TIP_EXTRA_WIDTH);
}

void tips_hide(HWND tip)
{
    if (IsWindowVisible(tip)) {
        ShowWindow(tip, SW_HIDE);
    }
}
