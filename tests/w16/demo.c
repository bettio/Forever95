/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A 16-bit window program for hand.shell's C:\WIN16\DEMO.EXE: a window of
 * its own class with its icon and its menu, what it paints with its icon
 * among it, a clock ticking once a second, and an About box from its
 * template. Built as W16DEMOT (demotest.c) it drives itself instead,
 * opening and closing its About box and ending at its third tick, and
 * prints what it saw for run.w16_demo.
 */
#include "kit.h"

#define IDM_ABOUT 100
#define IDM_EXIT 101
#define IDT_CLOCK 1

/* Whether the program drives itself: demotest.c's 1, demohand.c's 0. */
extern const int w16_demo_auto;

static HINSTANCE instance;
static int ticks;
static int painted;
static int about_seen;
static char line[48];

BOOL FAR PASCAL __export W16AboutProc(HWND hdlg, UINT msg, WPARAM wp, LPARAM lp)
{
    (void) lp;
    if (msg == WM_INITDIALOG) {
        about_seen = SendDlgItemMessage(hdlg, 200, STM_GETICON, 0, 0L) != 0;
        if (w16_demo_auto) {
            PostMessage(hdlg, WM_COMMAND, IDOK, 0L);
        }
        return TRUE;
    }
    if (msg == WM_COMMAND && (wp == IDOK || wp == IDCANCEL)) {
        EndDialog(hdlg, wp);
        return TRUE;
    }
    return FALSE;
}

static void paint(HWND hwnd)
{
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(hwnd, &ps);
    HBRUSH brush = CreateSolidBrush(RGB(0, 128, 128));
    HPEN pen = CreatePen(PS_SOLID, 2, RGB(128, 0, 0));
    HGDIOBJ old_brush = SelectObject(dc, brush);
    HGDIOBJ old_pen = SelectObject(dc, pen);
    RECT rc;

    GetClientRect(hwnd, &rc);
    SetBkMode(dc, TRANSPARENT);
    TextOut(dc, 52, 12, "Hello from a 16-bit program", 27);
    wsprintf(line, "The clock has ticked %d times.", ticks);
    TextOut(dc, 52, 32, line, lstrlen(line));
    DrawIcon(dc, 10, 10, LoadIcon(instance, MAKEINTRESOURCE(1)));
    Rectangle(dc, 10, 60, 110, 120);
    Ellipse(dc, 130, 60, 230, 120);
    MoveTo(dc, 10, 136);
    LineTo(dc, rc.right - 10, 136);
    SelectObject(dc, old_pen);
    SelectObject(dc, old_brush);
    DeleteObject(pen);
    DeleteObject(brush);
    EndPaint(hwnd, &ps);
    painted++;
}

LRESULT FAR PASCAL __export W16DemoProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CREATE:
        SetTimer(hwnd, IDT_CLOCK, 1000, NULL);
        return 0;
    case WM_TIMER:
        ticks++;
        InvalidateRect(hwnd, NULL, TRUE);
        if (w16_demo_auto && ticks == 2) {
            PostMessage(hwnd, WM_COMMAND, IDM_ABOUT, 0L);
        }
        if (w16_demo_auto && ticks == 3) {
            PostMessage(hwnd, WM_COMMAND, IDM_EXIT, 0L);
        }
        return 0;
    case WM_PAINT:
        paint(hwnd);
        return 0;
    case WM_COMMAND:
        if (wp == IDM_ABOUT) {
            DialogBox(instance, "About", hwnd, (DLGPROC) W16AboutProc);
        } else if (wp == IDM_EXIT) {
            DestroyWindow(hwnd);
        }
        return 0;
    case WM_DESTROY:
        KillTimer(hwnd, IDT_CLOCK);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProc(hwnd, msg, wp, lp);
}

int w16_main(void)
{
    WNDCLASS wc;
    HWND hwnd;
    HMENU menu;
    MSG msg;

    instance = (HINSTANCE) w16_init[5];
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = W16DemoProc;
    wc.cbClsExtra = 0;
    wc.cbWndExtra = 0;
    wc.hInstance = instance;
    wc.hIcon = LoadIcon(instance, MAKEINTRESOURCE(1));
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    wc.lpszMenuName = "DemoMenu";
    wc.lpszClassName = "W16DEMO";
    RegisterClass(&wc);
    hwnd = CreateWindow("W16DEMO", "Forever95's 16-bit demo", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT,
                        0, 360, 220, NULL, NULL, instance, NULL);
    menu = GetMenu(hwnd);
    ShowWindow(hwnd, SW_SHOWNORMAL);
    UpdateWindow(hwnd);
    while (GetMessage(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    if (w16_demo_auto) {
        w16_line("demo");
        w16_dec("class_icon", wc.hIcon != NULL);
        w16_dec("menu", menu != NULL);
        w16_dec("painted", painted >= 2);
        w16_dec("ticked", ticks >= 3);
        w16_dec("about", about_seen);
        w16_flush();
        return 16;
    }
    return msg.wParam;
}
