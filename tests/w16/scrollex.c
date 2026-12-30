/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A window and a DC scrolled: what is uncovered, told as a rectangle and as a
 * region, whole and within a clip.
 */
#include "kit.h"

const char w16_name[] = "W16SCREX";

static void box(const char *key, const RECT *r)
{
    w16_text("of", key);
    w16_dec("l", r->left);
    w16_dec("t", r->top);
    w16_dec("r", r->right);
    w16_dec("b", r->bottom);
}

/* A region's bounds, as the clip that it makes. */
static void bounds_of(HRGN region, RECT *bounds)
{
    HDC screen = GetDC(NULL);
    HDC dc = CreateCompatibleDC(screen);
    HBITMAP paper = CreateCompatibleBitmap(screen, 120, 60);
    HBITMAP old = SelectObject(dc, paper);

    SelectClipRgn(dc, region);
    GetClipBox(dc, bounds);
    SelectObject(dc, old);
    DeleteObject(paper);
    DeleteDC(dc);
    ReleaseDC(NULL, screen);
}

static void scrolled(const char *tag, HWND hwnd, int dx, int dy, const RECT *part, const RECT *clip)
{
    HRGN region = CreateRectRgn(0, 0, 1, 1);
    RECT update = {7, 7, 7, 7};
    RECT bounds;

    ValidateRect(hwnd, NULL);
    w16_line(tag);
    w16_dec("kind", ScrollWindowEx(hwnd, dx, dy, part, clip, region, &update, SW_INVALIDATE));
    box("update", &update);
    bounds_of(region, &bounds);
    box("region", &bounds);
    w16_flush();
    w16_line(tag);
    w16_dec("owed", GetUpdateRect(hwnd, &bounds, FALSE));
    box("owed", &bounds);
    w16_flush();
    DeleteObject(region);
}

static void drawn(const char *tag, HDC dc, int dx, int dy, const RECT *part, const RECT *clip)
{
    HRGN region = CreateRectRgn(0, 0, 1, 1);
    RECT update = {7, 7, 7, 7};
    RECT bounds;

    w16_line(tag);
    w16_dec("done", ScrollDC(dc, dx, dy, part, clip, region, &update));
    box("update", &update);
    bounds_of(region, &bounds);
    box("region", &bounds);
    w16_flush();
    DeleteObject(region);
}

int w16_main(void)
{
    static const RECT part = {10, 10, 60, 40};
    static const RECT clip = {0, 0, 80, 30};
    HWND hwnd = CreateWindow("STATIC", "", WS_POPUP | WS_VISIBLE, 0, 0, 100, 50, NULL, NULL,
                             (HINSTANCE) w16_init[5], NULL);
    HDC dc;

    UpdateWindow(hwnd);
    scrolled("right", hwnd, 10, 0, NULL, NULL);
    scrolled("both", hwnd, 10, -5, NULL, NULL);
    scrolled("part", hwnd, 0, 8, &part, NULL);
    scrolled("clipped", hwnd, 0, 8, &part, &clip);
    scrolled("not", hwnd, 0, 0, NULL, NULL);
    ValidateRect(hwnd, NULL);
    dc = GetDC(hwnd);
    drawn("dc_part", dc, 0, 8, &part, &part);
    drawn("dc_clipped", dc, -4, 0, &part, &clip);
    ReleaseDC(hwnd, dc);
    DestroyWindow(hwnd);
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
