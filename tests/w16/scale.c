/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Origins moved and extents scaled, in the old form, which answers the pair
 * before in a long, and in the newer one, which writes it; what a DC has,
 * read by both; points taken from the device's back to the program's; and the
 * size that a program gives a bitmap for its own use, in the old form.
 */
#include "kit.h"

const char w16_name[] = "W16SCALE";

static void now(const char *tag, HDC hdc)
{
    POINT point = {77, 77};
    SIZE window = {77, 77};
    SIZE view = {77, 77};

    w16_line(tag);
    w16_hex("org", GetViewportOrg(hdc), 8);
    w16_dec("answer", GetViewportOrgEx(hdc, &point));
    w16_dec("x", point.x);
    w16_dec("y", point.y);
    w16_hex("window", GetWindowExt(hdc), 8);
    w16_hex("view", GetViewportExt(hdc), 8);
    GetWindowExtEx(hdc, &window);
    GetViewportExtEx(hdc, &view);
    w16_dec("same", window.cx == LOWORD(GetWindowExt(hdc)) && view.cy == HIWORD(GetViewportExt(hdc)));
    w16_flush();
}

static void origins(HDC hdc)
{
    POINT point = {77, 77};

    SetViewportOrg(hdc, 10, -20);
    w16_line("moved");
    w16_hex("old", OffsetViewportOrg(hdc, 5, 6), 8);
    w16_dec("answer", OffsetViewportOrgEx(hdc, -100, 200, &point));
    w16_dec("x", point.x);
    w16_dec("y", point.y);
    w16_dec("none", OffsetViewportOrgEx(hdc, 1, 1, NULL));
    w16_flush();
    now("origin", hdc);
}

static void extents(HDC hdc)
{
    SIZE size = {77, 77};
    POINT point = {77, 77};

    w16_line("text");
    w16_hex("window", ScaleWindowExt(hdc, 3, 2, 5, 4), 8);
    w16_hex("view", ScaleViewportExt(hdc, 3, 2, 5, 4), 8);
    w16_flush();
    now("text_now", hdc);
    SetMapMode(hdc, MM_ANISOTROPIC);
    SetWindowExt(hdc, 100, 200);
    SetViewportExt(hdc, 300, -400);
    w16_line("scaled");
    w16_hex("window", ScaleWindowExt(hdc, 3, 2, -5, 4), 8);
    w16_hex("view", ScaleViewportExt(hdc, 1, 3, 1, 7), 8);
    w16_dec("answer", ScaleWindowExtEx(hdc, 2, 1, 3, 1, &size));
    w16_dec("cx", size.cx);
    w16_dec("cy", size.cy);
    w16_flush();
    now("scaled_now", hdc);
    w16_line("nowhere");
    w16_dec("answer", ScaleWindowExtEx(hdc, 1, 2, 1, 3, NULL));
    w16_hex("null_dc", ScaleWindowExt(NULL, 1, 2, 1, 3), 8);
    size.cx = 77;
    w16_dec("null_ex", ScaleWindowExtEx(NULL, 1, 2, 1, 3, &size));
    w16_dec("cx", size.cx);
    w16_dec("view_ex", ScaleViewportExtEx(NULL, 1, 2, 1, 3, &size));
    w16_dec("cx", size.cx);
    w16_flush();
    point.x = 77;
    w16_line("nowhere_moved");
    w16_hex("old", OffsetViewportOrg(NULL, 1, 2), 8);
    w16_dec("answer", OffsetViewportOrgEx(NULL, 1, 2, &point));
    w16_dec("x", point.x);
    w16_flush();
    now("last", hdc);
    now("no_dc", NULL);
}

static void points(HDC hdc)
{
    static POINT many[70];
    POINT three[3];
    int at;
    int right = 0;

    SetMapMode(hdc, MM_ANISOTROPIC);
    SetWindowOrg(hdc, 5, 6);
    SetWindowExt(hdc, 10, 10);
    SetViewportOrg(hdc, 100, 50);
    SetViewportExt(hdc, 20, -40);
    three[0].x = 100;
    three[0].y = 50;
    three[1].x = 121;
    three[1].y = 9;
    three[2].x = -7;
    three[2].y = 8;
    w16_line("points");
    w16_dec("answer", DPtoLP(hdc, three, 2));
    for (at = 0; at < 3; at++) {
        w16_dec("x", three[at].x);
        w16_dec("y", three[at].y);
    }
    w16_dec("none", DPtoLP(hdc, three, 0));
    w16_flush();
    for (at = 0; at < 70; at++) {
        many[at].x = 100 + 20 * at;
        many[at].y = 50 - 40 * at;
    }
    DPtoLP(hdc, many, 70);
    for (at = 0; at < 70; at++) {
        right += many[at].x == 5 + 10 * at && many[at].y == 6 + 10 * at;
    }
    w16_line("many");
    w16_dec("right", right);
    w16_dec("back", LPtoDP(hdc, many, 70));
    w16_dec("x", many[69].x);
    w16_dec("y", many[69].y);
    w16_flush();
}

static void bitmaps(HDC hdc)
{
    HBITMAP bitmap = CreateCompatibleBitmap(hdc, 8, 8);
    SIZE size = {77, 77};

    w16_line("bitmap");
    w16_hex("first", GetBitmapDimension(bitmap), 8);
    w16_hex("before", SetBitmapDimension(bitmap, 300, -2), 8);
    w16_hex("now", GetBitmapDimension(bitmap), 8);
    w16_dec("answer", GetBitmapDimensionEx(bitmap, &size));
    w16_dec("cx", size.cx);
    w16_dec("cy", size.cy);
    w16_hex("again", SetBitmapDimension(bitmap, 0, 0), 8);
    w16_flush();
    DeleteObject(bitmap);
    w16_line("no_bitmap");
    w16_hex("get", GetBitmapDimension(NULL), 8);
    w16_hex("set", SetBitmapDimension(NULL, 1, 2), 8);
    w16_flush();
}

int w16_main(void)
{
    HDC hdc = CreateCompatibleDC(NULL);

    now("start", hdc);
    origins(hdc);
    extents(hdc);
    points(hdc);
    bitmaps(hdc);
    DeleteDC(hdc);
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
