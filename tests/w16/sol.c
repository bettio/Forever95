/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * What Windows 95's Solitaire asks of USER and GDI past WinMine: the cursor's
 * display count, a DC's origin on the screen, the brush origin set and given
 * back, a line's points handed to a procedure of the program's by LineDDA,
 * with the data it was given, and a bitmap with OS/2 1.x's header, loaded and
 * read back.
 */
#include "kit.h"

const char w16_name[] = "W16SOL";

#define POINTS 8

static int points;
static int xs[POINTS];
static int ys[POINTS];
static LPARAM seen;

void FAR PASCAL __export W16SolPoint(int x, int y, LPARAM data)
{
    if (points < POINTS) {
        xs[points] = x;
        ys[points] = y;
    }
    points++;
    seen = data;
}

LRESULT FAR PASCAL __export W16SolWnd(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    return DefWindowProc(hwnd, msg, wp, lp);
}

static void cursor_line(void)
{
    int hidden = ShowCursor(FALSE);
    int shown = ShowCursor(TRUE);

    w16_line("cursor");
    w16_dec("hidden", hidden);
    w16_dec("shown", shown);
    w16_flush();
}

static void origin_line(HWND hwnd)
{
    HDC dc = GetDC(hwnd);
    DWORD origin = GetDCOrg(dc);
    DWORD first = SetBrushOrg(dc, 3, 5);
    DWORD second = SetBrushOrg(dc, 0, 0);

    w16_line("origin");
    w16_dec("x", (int) LOWORD(origin));
    w16_dec("y", (int) HIWORD(origin));
    w16_hex("brush_first", first, 8);
    w16_hex("brush_second", second, 8);
    w16_flush();
    ReleaseDC(hwnd, dc);
}

/* A line's points as LineDDA hands them over, the first few named, and their count. */
static void dda_line(HINSTANCE instance, const char *tag, int x1, int y1, int x2, int y2)
{
    FARPROC proc = MakeProcInstance((FARPROC) W16SolPoint, instance);
    static const char *const names[POINTS][2] = {
        {"x0", "y0"}, {"x1", "y1"}, {"x2", "y2"}, {"x3", "y3"},
        {"x4", "y4"}, {"x5", "y5"}, {"x6", "y6"}, {"x7", "y7"},
    };
    int i;

    points = 0;
    seen = 0;
    LineDDA(x1, y1, x2, y2, (LINEDDAPROC) proc, 0x12345678L);
    FreeProcInstance(proc);
    w16_line(tag);
    w16_dec("points", points);
    for (i = 0; i < points && i < POINTS; i++) {
        w16_dec(names[i][0], xs[i]);
        w16_dec(names[i][1], ys[i]);
    }
    w16_hex("data", seen, 8);
    w16_flush();
}

static void core_line(HINSTANCE instance)
{
    HBITMAP card = LoadBitmap(instance, "CARD");
    HDC screen = GetDC(NULL);
    HDC dc = CreateCompatibleDC(screen);
    HBITMAP old;

    ReleaseDC(NULL, screen);
    w16_line("core");
    w16_dec("loaded", card != NULL);
    if (card != NULL) {
        old = SelectObject(dc, card);
        w16_hex("top_left", GetPixel(dc, 0, 0), 8);
        w16_hex("top_right", GetPixel(dc, 3, 0), 8);
        w16_hex("bottom_left", GetPixel(dc, 0, 1), 8);
        w16_hex("bottom_right", GetPixel(dc, 3, 1), 8);
        SelectObject(dc, old);
        DeleteObject(card);
    }
    w16_flush();
    DeleteDC(dc);
}

int w16_main(void)
{
    HINSTANCE instance = (HINSTANCE) w16_init[5];
    WNDCLASS wc;
    HWND hwnd;

    wc.style = 0;
    wc.lpfnWndProc = W16SolWnd;
    wc.cbClsExtra = 0;
    wc.cbWndExtra = 0;
    wc.hInstance = instance;
    wc.hIcon = NULL;
    wc.hCursor = NULL;
    wc.hbrBackground = NULL;
    wc.lpszMenuName = NULL;
    wc.lpszClassName = "W16SOL";
    RegisterClass(&wc);
    hwnd = CreateWindow("W16SOL", "W16SOL", WS_POPUP | WS_VISIBLE, 40, 30, 100, 50, NULL, NULL,
                        instance, NULL);
    cursor_line();
    origin_line(hwnd);
    dda_line(instance, "dda", 0, 0, 5, 2);
    dda_line(instance, "dda_back", 5, 2, 0, 0);
    dda_line(instance, "dda_none", 7, 7, 7, 7);
    core_line(instance);
    DestroyWindow(hwnd);
    return 16;
}
