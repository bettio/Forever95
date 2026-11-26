/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program's code, not kernel code. It is
 * built by a different compiler for a different target and keeps the Windows
 * spelling of the API it calls.
 */

/*
 * The views' own checks (ADR-219), a program compiled with programs/views
 * as SHELL.EXE is: a folder's list of a hundred items, laid out across then
 * down, with the scroll bar its rows need and LVM_ENSUREVISIBLE moving it;
 * the desktop's list, which never scrolls, beside it. It reports through its
 * exit status (ADR-029).
 */

#include "views.h"

#include "app_checks.h"

/* A folder window's list (SV4:29) and the desktop's (SD:24). */
#define FOLDER_STYLE 0x52200240UL
#define DESKTOP_STYLE 0x52002A40UL
#define ITEMS 100
/* A 312x271 client inside its scroll bar, as N13's (SV4:113): four icons a row. */
#define WIDTH 328
#define HEIGHT 271

static LRESULT WINAPI frame_procedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    return DefWindowProcA(window, message, wparam, lparam);
}

static BOOL scroll_shown(HWND list, int *position)
{
    SCROLLINFO info;

    info.cbSize = sizeof(info);
    info.fMask = SIF_ALL;
    info.nMin = 0;
    info.nMax = 0;
    info.nPage = 0;
    info.nPos = 0;
    info.nTrackPos = 0;
    *position = 0;
    if (!GetScrollInfo(list, SB_VERT, &info)) {
        return FALSE;
    }
    *position = info.nPos;

    return info.nMax > (int) info.nPage && info.nPage != 0;
}

void WinMainCRTStartup(void)
{
    HINSTANCE instance = GetModuleHandleA(0);
    WNDCLASSA frame_class;
    char *fill = (char *) &frame_class;
    unsigned long checks = 0;
    char name[16];
    POINT at;
    RECT client;
    RECT rect;
    int position = 0;

    for (unsigned index = 0; index < sizeof(frame_class); index++) {
        fill[index] = 0;
    }
    frame_class.lpfnWndProc = frame_procedure;
    frame_class.hInstance = instance;
    frame_class.lpszClassName = "ViewsCheck";
    if (!views_register(instance) || RegisterClassA(&frame_class) == 0) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }

    HWND frame = CreateWindowExA(0, "ViewsCheck", "views", WS_POPUP | WS_VISIBLE, 0, 0, 640, 480, 0,
                                 0, instance, 0);
    HWND folder = CreateWindowExA(0, "SysListView32", "", FOLDER_STYLE, 0, 0, WIDTH, HEIGHT, frame,
                                  (HMENU) 1, instance, 0);
    HWND desktop = CreateWindowExA(0, "SysListView32", "", DESKTOP_STYLE, 330, 0, WIDTH, HEIGHT,
                                   frame, (HMENU) 2, instance, 0);
    HICON icon = LoadIconA(0, (const char *) 32512);

    for (int index = 0; index < ITEMS; index++) {
        wsprintfA(name, "Item %d", index);
        listview_add(folder, name, icon, index);
        listview_add(desktop, name, icon, index);
    }

    GetClientRect(folder, &client);
    if (SendMessageA(folder, LVM_GETITEMCOUNT, 0, 0) == ITEMS && listview_data(folder, 99) == 99) {
        checks |= APP_VIEWS_SCROLL_MANY;
    }
    /* Across, then down: the client holds 4 a row, so item 5 heads the second. */
    if (SendMessageA(folder, LVM_GETITEMPOSITION, 3, (LPARAM) &at) && at.x == 225 + 21 &&
        at.y == 2 && SendMessageA(folder, LVM_GETITEMPOSITION, 4, (LPARAM) &at) && at.x == 21 &&
        at.y == 77) {
        checks |= APP_VIEWS_SCROLL_ROWS;
    }
    if (scroll_shown(folder, &position) && position == 0) {
        checks |= APP_VIEWS_SCROLL_BAR;
    }
    rect.left = LVIR_BOUNDS;
    if (SendMessageA(folder, LVM_ENSUREVISIBLE, 99, FALSE) && scroll_shown(folder, &position) &&
        position > 0 && SendMessageA(folder, LVM_GETITEMRECT, 99, (LPARAM) &rect) &&
        rect.top >= 0 && rect.bottom <= client.bottom) {
        checks |= APP_VIEWS_SCROLL_VISIBLE;
    }
    /* The desktop fills columns and keeps no scroll bar, whatever it holds. */
    if (!scroll_shown(desktop, &position) &&
        SendMessageA(desktop, LVM_GETITEMPOSITION, 1, (LPARAM) &at) && at.x == 21 && at.y == 77) {
        checks |= APP_VIEWS_SCROLL_DESKTOP;
    }

    DestroyWindow(frame);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
