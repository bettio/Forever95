/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A window with a DC of its own: the same at every GetDC and BeginPaint, with
 * what was set in it, drawing after EndPaint and where the window has gone;
 * and a group box painted by its own procedure into the DC it is handed.
 */
#include "kit.h"

const char w16_name[] = "W16OWNDC";

static HDC own;

static void facts(const char *tag, HDC hdc)
{
    int saved = SaveDC(hdc);

    w16_line(tag);
    w16_dec("same", hdc == own);
    w16_dec("saved", saved != 0);
    w16_dec("mode", GetMapMode(hdc));
    w16_hex("color", GetTextColor(hdc), 6);
    w16_dec("bk", GetBkMode(hdc));
    w16_flush();
    RestoreDC(hdc, saved);
}

static void box_of(const char *tag, HDC hdc)
{
    RECT rc;

    GetClipBox(hdc, &rc);
    w16_line(tag);
    w16_dec("left", rc.left);
    w16_dec("top", rc.top);
    w16_dec("right", rc.right);
    w16_dec("bottom", rc.bottom);
    w16_flush();
}

LRESULT FAR PASCAL __export W16OwnDCProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_PAINT) {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);

        facts("paint", hdc);
        box_of("clip", hdc);
        EndPaint(hwnd, &ps);
        facts("after", hdc);
        box_of("whole", hdc);
        SetPixel(hdc, 150, 100, RGB(255, 0, 0));
        w16_line("drawn");
        w16_hex("pixel", GetPixel(hdc, 150, 100), 6);
        w16_flush();
        return 0;
    }

    return DefWindowProc(hwnd, msg, wp, lp);
}

static void waiting(void)
{
    MSG msg;

    while (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE)) {
        DispatchMessage(&msg);
    }
}

/* Where the window was moved to, its DC draws: seen through the screen's. */
static void moved(HWND hwnd)
{
    HDC screen = GetDC(NULL);
    HBRUSH blue = CreateSolidBrush(RGB(0, 0, 255));
    HBRUSH was;

    was = SelectObject(own, blue);
    MoveWindow(hwnd, 60, 50, 220, 160, FALSE);
    PatBlt(own, 0, 0, 10, 10, PATCOPY);
    w16_line("moved");
    w16_hex("there", GetPixel(screen, 62, 52), 6);
    w16_hex("color", GetTextColor(own), 6);
    w16_dec("kept", SelectObject(own, was) == blue);
    w16_flush();
    box_of("larger", own);
    MoveWindow(hwnd, 30, 80, 220, 160, FALSE);
    was = SelectObject(own, blue);
    PatBlt(own, 0, 0, 10, 10, PATCOPY);
    SelectObject(own, was);
    w16_line("only_moved");
    w16_hex("there", GetPixel(screen, 32, 82), 6);
    w16_flush();
    DeleteObject(blue);
    ReleaseDC(NULL, screen);
}

static int ink(HDC hdc)
{
    int count = 0;
    int x;
    int y;

    for (y = 0; y < 60; y++) {
        for (x = 0; x < 150; x++) {
            count += GetPixel(hdc, x, y) != RGB(255, 255, 255);
        }
    }

    return count;
}

/* A group box drawn into the DC its procedure is handed, its window's own BeginPaint's. */
static void given(HWND hwnd, HINSTANCE instance)
{
    HWND box = CreateWindow("BUTTON", "Text", WS_CHILD | WS_VISIBLE | BS_GROUPBOX, 10, 10, 150, 60,
                            hwnd, 5, instance, NULL);
    FARPROC proc = (FARPROC) GetWindowLong(box, GWL_WNDPROC);
    HDC hdc;

    UpdateWindow(box);
    hdc = GetDC(box);
    PatBlt(hdc, 0, 0, 150, 60, WHITENESS);
    w16_line("group");
    CallWindowProc(proc, box, WM_PAINT, (WPARAM) hdc, 0L);
    w16_dec("painted", ink(hdc) > 20);
    ReleaseDC(box, hdc);
    w16_flush();
    DestroyWindow(box);
}

int w16_main(void)
{
    HINSTANCE instance = (HINSTANCE) w16_init[5];
    WNDCLASS wc = {0};
    HWND hwnd;
    RECT rc;
    HDC hdc;

    wc.style = CS_OWNDC;
    wc.lpfnWndProc = W16OwnDCProc;
    wc.hInstance = instance;
    wc.hbrBackground = GetStockObject(WHITE_BRUSH);
    wc.lpszClassName = "W16OwnDC";
    RegisterClass(&wc);
    hwnd = CreateWindow("W16OwnDC", "", WS_POPUP | WS_VISIBLE, 20, 20, 200, 150, NULL, NULL, instance,
                        NULL);
    own = GetDC(hwnd);
    SetTextColor(own, RGB(0, 128, 0));
    SetBkMode(own, TRANSPARENT);
    facts("got", own);
    w16_line("release");
    w16_dec("answer", ReleaseDC(hwnd, own));
    w16_flush();
    facts("released", own);
    hdc = GetDC(hwnd);
    facts("again", hdc);
    ReleaseDC(hwnd, hdc);
    waiting();
    SetRect(&rc, 10, 10, 60, 60);
    InvalidateRect(hwnd, &rc, TRUE);
    UpdateWindow(hwnd);
    moved(hwnd);
    ValidateRect(hwnd, NULL);
    given(hwnd, instance);
    ValidateRect(hwnd, NULL);
    DestroyWindow(hwnd);
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
