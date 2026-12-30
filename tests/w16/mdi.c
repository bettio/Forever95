/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Windows within windows for 16-bit code: a client of the MDICLIENT class
 * with its CLIENTCREATESTRUCT, children made by WM_MDICREATE and what they
 * are told, the messages to the client, the frame's and the children's
 * default procedures, and windows moved together.
 */
#include "kit.h"

const char w16_name[] = "W16MDI";

static HWND client;
static HINSTANCE instance;
static int quiet;

static int number_of(HWND hwnd)
{
    return hwnd == NULL ? 0 : GetWindowWord(hwnd, 0);
}

LRESULT FAR PASCAL __export W16MdiFrame(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_CREATE) {
        CLIENTCREATESTRUCT made;

        made.hWindowMenu = NULL;
        made.idFirstChild = 500;
        client = CreateWindow("MDICLIENT", NULL, WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN, 0, 0, 0,
                              0, hwnd, 0xCAC, instance, (LPSTR) &made);
        return 0;
    }
    if (msg == WM_COMMAND && !quiet) {
        w16_line("frame_command");
        w16_dec("id", wp);
        w16_hex("lparam", lp, 8);
        w16_flush();
    }

    return DefFrameProc(hwnd, client, msg, wp, lp);
}

LRESULT FAR PASCAL __export W16MdiChild(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    static int made;

    if (msg == WM_CREATE) {
        CREATESTRUCT FAR *cs = (CREATESTRUCT FAR *) lp;
        MDICREATESTRUCT FAR *mdi = (MDICREATESTRUCT FAR *) cs->lpCreateParams;

        SetWindowWord(hwnd, 0, ++made);
        w16_line("child");
        w16_text("title", mdi->szTitle);
        w16_text("class", mdi->szClass);
        w16_dec("owner", mdi->hOwner == instance);
        w16_dec("x", mdi->x);
        w16_dec("y", mdi->y);
        w16_dec("cx", mdi->cx);
        w16_dec("cy", mdi->cy);
        w16_hex("style", mdi->style, 8);
        w16_hex("lparam", mdi->lParam, 8);
        w16_dec("id", GetWindowWord(hwnd, GWW_ID));
        w16_flush();
    }
    if (msg == WM_MDIACTIVATE && !quiet) {
        w16_line("activate");
        w16_dec("me", number_of(hwnd));
        w16_dec("on", wp);
        w16_dec("active", number_of(LOWORD(lp)));
        w16_dec("deactive", number_of(HIWORD(lp)));
        w16_flush();
    }

    return DefMDIChildProc(hwnd, msg, wp, lp);
}

static HWND child(const char *title, int x, int y, LPARAM lparam)
{
    MDICREATESTRUCT made;

    made.szClass = "W16MdiChild";
    made.szTitle = title;
    made.hOwner = instance;
    made.x = x;
    made.y = y;
    made.cx = 150;
    made.cy = 80;
    made.style = 0;
    made.lParam = lparam;

    return (HWND) LOWORD(SendMessage(client, WM_MDICREATE, 0, (LPARAM) (MDICREATESTRUCT FAR *) &made));
}

static void show_active(const char *tag)
{
    LRESULT active = SendMessage(client, WM_MDIGETACTIVE, 0, 0L);

    w16_line(tag);
    w16_dec("active", number_of(LOWORD(active)));
    w16_dec("maximized", HIWORD(active));
    w16_flush();
}

static void moved(HWND one, HWND two)
{
    HDWP positions = BeginDeferWindowPos(2);
    RECT rc;
    POINT at;

    w16_line("defer");
    w16_dec("begun", positions != NULL);
    positions = DeferWindowPos(positions, one, NULL, 5, 6, 120, 70, SWP_NOZORDER | SWP_NOACTIVATE);
    w16_dec("first", positions != NULL);
    positions = DeferWindowPos(positions, two, NULL, 25, 36, 0, 0,
                               SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOSIZE);
    w16_dec("second", positions != NULL);
    w16_dec("ended", EndDeferWindowPos(positions));
    GetWindowRect(one, &rc);
    at.x = rc.left;
    at.y = rc.top;
    ScreenToClient(client, &at);
    w16_dec("x1", at.x);
    w16_dec("y1", at.y);
    w16_dec("cx1", rc.right - rc.left);
    w16_dec("cy1", rc.bottom - rc.top);
    GetWindowRect(two, &rc);
    at.x = rc.left;
    at.y = rc.top;
    ScreenToClient(client, &at);
    w16_dec("x2", at.x);
    w16_dec("y2", at.y);
    w16_dec("cx2", rc.right - rc.left);
    w16_flush();
}

int w16_main(void)
{
    WNDCLASS wc = {0};
    HWND frame;
    HWND one;
    HWND two;
    HMENU menu;
    HMENU windows;
    HMENU was;
    char text[40];
    MSG msg;

    instance = (HINSTANCE) w16_init[5];
    wc.lpfnWndProc = W16MdiFrame;
    wc.hInstance = instance;
    wc.lpszClassName = "W16MdiFrame";
    RegisterClass(&wc);
    wc.lpfnWndProc = W16MdiChild;
    wc.cbWndExtra = 2;
    wc.lpszClassName = "W16MdiChild";
    RegisterClass(&wc);
    menu = CreateMenu();
    windows = CreatePopupMenu();
    AppendMenu(windows, MF_STRING, 7, "Cascade");
    AppendMenu(menu, MF_POPUP, (UINT) windows, "&Window");
    frame = CreateWindow("W16MdiFrame", "Frame", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, 20, 20, 500,
                         350, NULL, menu, instance, NULL);
    ShowWindow(frame, SW_SHOWNORMAL);
    w16_line("client");
    w16_dec("made", client != NULL);
    w16_dec("id", GetWindowWord(client, GWW_ID));
    w16_flush();
    one = child("One", 10, 20, 0x11112222L);
    two = child("Two", CW_USEDEFAULT, 0, 0L);
    w16_line("made");
    w16_dec("one", number_of(one));
    w16_dec("two", number_of(two));
    w16_flush();
    show_active("second");
    SendMessage(client, WM_MDIACTIVATE, (WPARAM) one, 0L);
    show_active("first");
    SendMessage(client, WM_MDINEXT, (WPARAM) one, 0L);
    show_active("next");
    was = (HMENU) LOWORD(SendMessage(client, WM_MDISETMENU, 0, MAKELPARAM(menu, windows)));
    w16_line("menu");
    w16_dec("was", was == menu);
    w16_dec("items", GetMenuItemCount(windows));
    GetMenuString(windows, 500, text, sizeof(text), MF_BYCOMMAND);
    w16_text("first", text);
    GetMenuString(windows, 501, text, sizeof(text), MF_BYCOMMAND);
    w16_text("second", text);
    w16_flush();
    moved(one, two);
    SendMessage(frame, WM_COMMAND, 500, 0L);
    show_active("chosen");
    quiet = 1;
    SendMessage(client, WM_MDIMAXIMIZE, (WPARAM) one, 0L);
    show_active("maximized");
    SendMessage(client, WM_MDIRESTORE, (WPARAM) one, 0L);
    show_active("restored");
    msg.hwnd = two;
    msg.message = WM_KEYDOWN;
    msg.wParam = 'A';
    msg.lParam = 1;
    w16_line("accelerator");
    w16_dec("plain", TranslateMDISysAccel(client, &msg));
    w16_flush();
    SendMessage(client, WM_MDIDESTROY, (WPARAM) one, 0L);
    w16_line("closed");
    w16_dec("one", IsWindow(one));
    w16_dec("two", IsWindow(two));
    w16_flush();
    show_active("last");
    w16_line("cascade");
    w16_dec("cascade", LOWORD(SendMessage(client, WM_MDICASCADE, 0, 0L)));
    w16_dec("tile", LOWORD(SendMessage(client, WM_MDITILE, 0, 0L)));
    w16_dec("icons", LOWORD(SendMessage(client, WM_MDIICONARRANGE, 0, 0L)));
    w16_flush();
    DestroyWindow(frame);
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
