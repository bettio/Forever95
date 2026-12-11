/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The 16-bit half of W1's message pair (Q101MS16, with app_w16_msg32's
 * Q101MS32): a window that WinExecs a 32-bit program, the two sending each
 * other the messages Win16 packs or points with, and what each window's
 * procedure gets. Handles print as relations. Each adds an item to the
 * other's list box with LB_ADDSTRING, and the 16-bit one reads its own list
 * at the end.
 */
#include "kit.h"

const char w16_name[] = "W16MSG";

static UINT msg_ready;
static UINT msg_begin;
static UINT msg_end;
static UINT msg_done;
static int logging;
static int done;
static HWND hwnd16;
static HWND hwnd32;
static HWND list16;
static HWND list32;
static char text[64];

static void got_halves(UINT msg, WPARAM wp)
{
    w16_line("got");
    w16_hex("msg", msg, 4);
    w16_hex("wp", wp, 4);
}

LRESULT FAR PASCAL __export W16MsgProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == msg_ready) {
        hwnd32 = (HWND) LOWORD(lp);
        list32 = (HWND) wp;
        return 0;
    }
    if (msg == msg_begin || msg == msg_end) {
        logging = msg == msg_begin;
        return 0;
    }
    if (msg == msg_done) {
        done = 1;
        return 0;
    }
    if (!logging) {
        return DefWindowProc(hwnd, msg, wp, lp);
    }
    switch (msg) {
    case WM_CTLCOLOR:
        w16_line("got");
        w16_hex("msg", msg, 4);
        w16_dec("wp_set", wp != 0);
        w16_dec("lp_low_is_hwnd32", (HWND) LOWORD(lp) == hwnd32);
        w16_hex("lp_high", HIWORD(lp), 4);
        w16_flush();
        return 0;
    case WM_COMMAND:
    case WM_ACTIVATE:
        got_halves(msg, wp);
        w16_dec("lp_low_is_hwnd32", (HWND) LOWORD(lp) == hwnd32);
        w16_hex("lp_high", HIWORD(lp), 4);
        w16_flush();
        return 0;
    case WM_HSCROLL:
        got_halves(msg, wp);
        w16_hex("lp_low", LOWORD(lp), 4);
        w16_dec("lp_high_is_hwnd32", (HWND) HIWORD(lp) == hwnd32);
        w16_flush();
        return 0;
    case WM_MENUSELECT:
        got_halves(msg, wp);
        w16_hex("lp", lp, 8);
        w16_flush();
        return 0;
    case WM_SETTEXT:
        w16_line("got");
        w16_hex("msg", msg, 4);
        w16_text("text", (LPCSTR) lp);
        w16_flush();
        return TRUE;
    case WM_GETTEXT:
        w16_line("got");
        w16_hex("msg", msg, 4);
        w16_hex("wp", wp, 4);
        w16_flush();
        lstrcpy((LPSTR) lp, "TEXT16");
        return 6;
    case WM_USER + 1:
        w16_line("got");
        w16_hex("msg", msg, 4);
        w16_hex("wp", wp, 4);
        w16_hex("lp", lp, 8);
        w16_flush();
        return 0x5555AAAAL;
    }
    return DefWindowProc(hwnd, msg, wp, lp);
}

static void pump_until(int *flag)
{
    DWORD start = GetTickCount();
    MSG m;

    while (!*flag && GetTickCount() - start < 15000) {
        while (PeekMessage(&m, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&m);
            DispatchMessage(&m);
        }
    }
}

static void sent(const char *what, LRESULT answer)
{
    w16_line("sent");
    w16_text("what", what);
    w16_hex("answer", answer, 8);
    w16_flush();
}

int w16_main(void)
{
    HINSTANCE instance = (HINSTANCE) w16_init[5];
    char command[64];
    WNDCLASS wc;
    HDC dc;
    DWORD start;

    msg_ready = RegisterWindowMessage("W16_READY");
    msg_begin = RegisterWindowMessage("W16_BEGIN");
    msg_end = RegisterWindowMessage("W16_END");
    msg_done = RegisterWindowMessage("W16_DONE");
    wc.style = 0;
    wc.lpfnWndProc = W16MsgProc;
    wc.cbClsExtra = 0;
    wc.cbWndExtra = 0;
    wc.hInstance = instance;
    wc.hIcon = NULL;
    wc.hCursor = NULL;
    wc.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    wc.lpszMenuName = NULL;
    wc.lpszClassName = "W16MSG16";
    RegisterClass(&wc);
    hwnd16 = CreateWindow("W16MSG16", "W16 16", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 20, 20, 300, 200,
                          NULL, NULL, instance, NULL);
    list16 = CreateWindow("LISTBOX", "", WS_CHILD | WS_VISIBLE | WS_BORDER, 10, 10, 120, 80, hwnd16,
                          (HMENU) 1, instance, NULL);
    wsprintf(command, "C:\\W16\\MSG32.EXE %04X", (WORD) hwnd16);
    w16_line("started");
    w16_dec("winexec_ok", WinExec(command, SW_SHOWNORMAL) >= 32);
    w16_flush();
    start = GetTickCount();
    while (hwnd32 == NULL && GetTickCount() - start < 15000) {
        MSG m;

        while (PeekMessage(&m, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&m);
            DispatchMessage(&m);
        }
    }
    w16_line("ready");
    w16_dec("hwnd32", hwnd32 != NULL);
    w16_flush();
    if (hwnd32 == NULL) {
        return 1;
    }

    SendMessage(hwnd32, msg_begin, 0, 0L);
    sent("WM_COMMAND", SendMessage(hwnd32, WM_COMMAND, 0x1234, MAKELONG((WORD) hwnd16, 0x0005)));
    dc = GetDC(hwnd16);
    sent("WM_CTLCOLOR", SendMessage(hwnd32, WM_CTLCOLOR, (WPARAM) dc,
                                    MAKELONG((WORD) hwnd16, CTLCOLOR_BTN)));
    ReleaseDC(hwnd16, dc);
    sent("WM_HSCROLL", SendMessage(hwnd32, WM_HSCROLL, SB_THUMBPOSITION, MAKELONG(77, (WORD) hwnd16)));
    sent("WM_MENUSELECT", SendMessage(hwnd32, WM_MENUSELECT, 0x0042, MAKELONG(MF_POPUP, 0)));
    sent("WM_ACTIVATE", SendMessage(hwnd32, WM_ACTIVATE, WA_ACTIVE, MAKELONG((WORD) hwnd16, 0)));
    sent("WM_SETTEXT", SendMessage(hwnd32, WM_SETTEXT, 0, (LPARAM) (LPSTR) "From16"));
    text[0] = '\0';
    sent("WM_GETTEXT", SendMessage(hwnd32, WM_GETTEXT, sizeof(text), (LPARAM) (LPSTR) text));
    w16_line("gettext");
    w16_text("text", text);
    w16_flush();
    sent("WM_USER+1", SendMessage(hwnd32, WM_USER + 1, 0xABCD, 0x12345678L));
    w16_line("other_wndproc");
    w16_dec("thunk", GetWindowLong(hwnd32, GWL_WNDPROC) != 0);
    w16_flush();
    sent("LB_ADDSTRING", SendMessage(list32, LB_ADDSTRING, 0, (LPARAM) (LPSTR) "item16"));
    SendMessage(hwnd32, msg_end, 0, 0L);
    pump_until(&done);
    w16_line("done");
    w16_dec("done", done);
    w16_flush();
    text[0] = '\0';
    SendMessage(list16, LB_GETTEXT, 0, (LPARAM) (LPSTR) text);
    w16_line("list16");
    w16_dec("count", (int) SendMessage(list16, LB_GETCOUNT, 0, 0L));
    w16_text("item", text);
    w16_flush();

    SendMessage(hwnd32, WM_CLOSE, 0, 0L);
    start = GetTickCount();
    while (IsWindow(hwnd32) && GetTickCount() - start < 5000) {
        MSG m;

        while (PeekMessage(&m, NULL, 0, 0, PM_REMOVE)) {
            DispatchMessage(&m);
        }
    }
    DestroyWindow(hwnd16);
    return 16;
}
