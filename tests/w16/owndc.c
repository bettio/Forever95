/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A window with a DC of its own: the same at every GetDC and BeginPaint, with
 * what was set in it, drawing after EndPaint and where the window has gone;
 * and controls painted by their own procedures into the DC they are handed.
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
    HBRUSH green = CreateSolidBrush(RGB(0, 255, 0));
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
    /* Another colour: the window has taken the blue along. */
    was = SelectObject(own, green);
    PatBlt(own, 0, 0, 10, 10, PATCOPY);
    SelectObject(own, was);
    w16_line("only_moved");
    w16_hex("there", GetPixel(screen, 32, 82), 6);
    w16_flush();
    DeleteObject(blue);
    DeleteObject(green);
    ReleaseDC(NULL, screen);
}

/*
 * A control's place made white. A brush does it: the reference machine's
 * display does nothing for WHITENESS.
 */
static void whiten(HDC hdc)
{
    RECT rc;

    SetRect(&rc, 0, 0, 150, 60);
    FillRect(hdc, &rc, GetStockObject(WHITE_BRUSH));
}

/* The pixels of a control that are not white any more, from column @p left on. */
static int ink(HDC hdc, int left)
{
    int count = 0;
    int x;
    int y;

    for (y = 0; y < 60; y++) {
        for (x = left; x < 150; x++) {
            count += GetPixel(hdc, x, y) != RGB(255, 255, 255);
        }
    }

    return count;
}

/*
 * A control drawn into the DC its procedure is handed, one of its window's:
 * all of it, though it owes the screen nothing, and what it does owe it still
 * owes afterwards. The message @p add gives it an item; 0 for a control that
 * has none.
 */
static void given(HWND hwnd, HINSTANCE instance, LPCSTR cls, DWORD style, UINT add)
{
    HWND control = CreateWindow(cls, "Text", WS_CHILD | WS_VISIBLE | style, 10, 10, 150, 60, hwnd, 5,
                                instance, NULL);
    FARPROC proc = (FARPROC) GetWindowLong(control, GWL_WNDPROC);
    HDC hdc;

    if (add != 0) {
        SendMessage(control, add, 0, (LPARAM) (LPSTR) "Item");
    }
    UpdateWindow(control);
    hdc = GetDC(control);
    whiten(hdc);
    w16_line("given");
    w16_text("class", cls);
    CallWindowProc(proc, control, WM_PAINT, (WPARAM) hdc, 0L);
    w16_dec("painted", ink(hdc, 0) > 20);
    w16_dec("owes", GetUpdateRect(control, NULL, FALSE) != 0);
    InvalidateRect(control, NULL, FALSE);
    CallWindowProc(proc, control, WM_PAINT, (WPARAM) hdc, 0L);
    w16_dec("still", GetUpdateRect(control, NULL, FALSE) != 0);
    ReleaseDC(control, hdc);
    w16_flush();
    DestroyWindow(control);
}

/* The same with a DC cut to the left half: a group box's frame stays within it. */
static void given_half(HWND hwnd, HINSTANCE instance)
{
    HWND box = CreateWindow("BUTTON", "Text", WS_CHILD | WS_VISIBLE | BS_GROUPBOX, 10, 10, 150, 60,
                            hwnd, 5, instance, NULL);
    FARPROC proc = (FARPROC) GetWindowLong(box, GWL_WNDPROC);
    HDC hdc;

    UpdateWindow(box);
    hdc = GetDC(box);
    whiten(hdc);
    IntersectClipRect(hdc, 0, 0, 75, 60);
    CallWindowProc(proc, box, WM_PAINT, (WPARAM) hdc, 0L);
    SelectClipRgn(hdc, NULL);
    w16_line("half");
    w16_dec("painted", ink(hdc, 0) > 20);
    w16_dec("beyond", ink(hdc, 75) != 0);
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
    given(hwnd, instance, "BUTTON", BS_GROUPBOX, 0);
    given(hwnd, instance, "STATIC", SS_LEFT, 0);
    given(hwnd, instance, "LISTBOX", WS_BORDER, LB_ADDSTRING);
    given(hwnd, instance, "COMBOBOX", CBS_DROPDOWNLIST, CB_ADDSTRING);
    given(hwnd, instance, "SCROLLBAR", SBS_HORZ, 0);
    given(hwnd, instance, "EDIT", WS_BORDER, 0);
    given_half(hwnd, instance);
    ValidateRect(hwnd, NULL);
    DestroyWindow(hwnd);
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
