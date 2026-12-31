/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Small calls of USER's: a window made an icon and opened again, icons
 * arranged and copied, a menu's item lit, what is typed ahead, the first
 * format of several that the clipboard has, colours set, and drawing held
 * back in a window.
 */
#include "kit.h"

const char w16_name[] = "W16WMORE";

static int changes;

LRESULT FAR PASCAL __export window_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_SYSCOLORCHANGE) {
        changes++;
    }

    return DefWindowProc(hwnd, message, wparam, lparam);
}

static void state(const char *tag, HWND hwnd, long answer)
{
    w16_line(tag);
    w16_dec("answer", answer);
    w16_dec("iconic", IsIconic(hwnd));
    w16_dec("zoomed", IsZoomed(hwnd));
    w16_dec("visible", IsWindowVisible(hwnd));
    w16_flush();
}

int w16_main(void)
{
    static UINT formats[3] = {CF_BITMAP, CF_OEMTEXT, CF_TEXT};
    static int which[2] = {COLOR_WINDOW, COLOR_BACKGROUND};
    static COLORREF colours[2], before[2];
    HINSTANCE instance = (HINSTANCE) w16_init[5];
    WNDCLASS wc;
    HWND hwnd, child;
    HMENU menu, popup;
    HICON icon, copy;
    HGLOBAL text;
    int i;

    wc.style = 0;
    wc.lpfnWndProc = window_proc;
    wc.cbClsExtra = 0;
    wc.cbWndExtra = 0;
    wc.hInstance = instance;
    wc.hIcon = LoadIcon(NULL, IDI_APPLICATION);
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = GetStockObject(WHITE_BRUSH);
    wc.lpszMenuName = NULL;
    wc.lpszClassName = "W16WMORE";
    RegisterClass(&wc);
    menu = CreateMenu();
    popup = CreatePopupMenu();
    AppendMenu(popup, MF_STRING, 11, "One");
    AppendMenu(menu, MF_POPUP, (UINT) popup, "&File");
    AppendMenu(menu, MF_STRING, 12, "&Go");
    hwnd = CreateWindow("W16WMORE", "more", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 40, 40, 300, 200, NULL, menu,
                        instance, NULL);

    w16_line("lit");
    w16_dec("on", HiliteMenuItem(hwnd, menu, 1, MF_BYPOSITION | MF_HILITE));
    w16_hex("state", GetMenuState(menu, 1, MF_BYPOSITION), 4);
    w16_dec("off", HiliteMenuItem(hwnd, menu, 12, MF_BYCOMMAND | MF_UNHILITE));
    w16_hex("then", GetMenuState(menu, 1, MF_BYPOSITION), 4);
    w16_dec("nobody", HiliteMenuItem(hwnd, menu, 99, MF_BYCOMMAND | MF_HILITE));
    w16_flush();

    CloseWindow(hwnd);
    state("closed", hwnd, 0);
    state("opened", hwnd, OpenIcon(hwnd) != 0);
    state("openagain", hwnd, OpenIcon(hwnd) != 0);
    ShowWindow(hwnd, SW_SHOWMAXIMIZED);
    CloseWindow(hwnd);
    state("frommax", hwnd, OpenIcon(hwnd) != 0);
    ShowWindow(hwnd, SW_RESTORE);
    state("bad", hwnd, OpenIcon((HWND) 0x7777) != 0);
    child = CreateWindow("W16WMORE", "in", WS_CHILD | WS_VISIBLE | WS_CAPTION | WS_MINIMIZE, 0, 0, 90, 60, hwnd,
                         NULL, instance, NULL);
    w16_line("arrange");
    w16_dec("some", ArrangeIconicWindows(hwnd) != 0);
    w16_dec("none", ArrangeIconicWindows(child));
    w16_dec("bad", ArrangeIconicWindows((HWND) 0x7777));
    w16_flush();

    icon = LoadIcon(NULL, IDI_HAND);
    copy = CopyIcon(instance, icon);
    w16_line("copy");
    w16_dec("made", copy != NULL);
    w16_dec("own", copy != icon);
    w16_dec("gone", DestroyIcon(copy));
    w16_dec("bad", CopyIcon(instance, NULL) != NULL);
    w16_dec("cursor", CopyCursor(instance, LoadCursor(NULL, IDC_WAIT)) != NULL);
    w16_flush();

    w16_line("input");
    w16_dec("waits", GetInputState());
    PostMessage(hwnd, WM_KEYDOWN, 'A', 1L);
    w16_dec("posted", GetInputState());
    w16_flush();

    OpenClipboard(hwnd);
    EmptyClipboard();
    CloseClipboard();
    w16_line("format");
    w16_dec("empty", GetPriorityClipboardFormat(formats, 3));
    text = GlobalAlloc(GMEM_MOVEABLE | GMEM_DDESHARE, 8);
    lstrcpy(GlobalLock(text), "text");
    GlobalUnlock(text);
    OpenClipboard(hwnd);
    SetClipboardData(CF_TEXT, text);
    CloseClipboard();
    w16_dec("made", GetPriorityClipboardFormat(formats, 3));
    w16_dec("last", GetPriorityClipboardFormat(formats + 2, 1));
    w16_dec("other", GetPriorityClipboardFormat(formats, 1));
    w16_dec("nolist", GetPriorityClipboardFormat(formats, 0));
    w16_flush();

    w16_line("locked");
    w16_dec("lock", LockWindowUpdate(hwnd));
    w16_dec("twice", LockWindowUpdate(hwnd));
    w16_dec("other", LockWindowUpdate(child));
    w16_dec("free", LockWindowUpdate(NULL));
    w16_dec("again", LockWindowUpdate(NULL));
    w16_flush();

    w16_line("letters");
    w16_dec("a", IsCharLower('a') != 0);
    w16_dec("A", IsCharLower('A') != 0);
    w16_dec("1", IsCharLower('1') != 0);
    w16_dec("e'", IsCharLower((char) 0xE9) != 0);
    w16_flush();

    i = (int) GetDoubleClickTime();
    SetDoubleClickTime(321);
    w16_line("twice");
    w16_dec("set", GetDoubleClickTime());
    SetDoubleClickTime(0);
    w16_dec("zero", GetDoubleClickTime());
    SetDoubleClickTime(i);
    w16_flush();

    for (i = 0; i < 2; i++) {
        before[i] = GetSysColor(which[i]);
        colours[i] = RGB(1 + i, 2 + i, 3 + i);
    }
    SetSysColors(2, which, colours);
    w16_line("colours");
    w16_hex("window", GetSysColor(COLOR_WINDOW), 6);
    w16_hex("back", GetSysColor(COLOR_BACKGROUND), 6);
    w16_dec("told", changes);
    SetSysColors(2, which, before);
    w16_dec("again", GetSysColor(COLOR_WINDOW) == before[0]);
    w16_flush();
    DestroyWindow(hwnd);
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
