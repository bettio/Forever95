/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The system menu of a window and of one within another, entry by entry, and
 * what becomes of "Switch To...", which Windows 3.1 has there and a program
 * may put its own entry in the place of.
 */
#include "kit.h"

const char w16_name[] = "W16SYSMN";

LRESULT FAR PASCAL __export window_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    return DefWindowProc(hwnd, message, wparam, lparam);
}

LRESULT FAR PASCAL __export child_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    return DefMDIChildProc(hwnd, message, wparam, lparam);
}

static void entries(const char *tag, HWND hwnd, int states)
{
    HMENU menu = GetSystemMenu(hwnd, FALSE);
    int i, count = GetMenuItemCount(menu);

    w16_line(tag);
    w16_dec("menu", menu != NULL);
    w16_dec("count", count);
    w16_flush();
    for (i = 0; i < count; i++) {
        char text[40];
        char *tab;

        GetMenuString(menu, i, text, sizeof(text), MF_BYPOSITION);
        w16_line("entry");
        w16_dec("at", i);
        w16_hex("id", GetMenuItemID(menu, i), 4);
        if (states) {
            w16_hex("state", GetMenuState(menu, i, MF_BYPOSITION), 4);
        }
        for (tab = text; *tab != '\0' && *tab != '\t'; tab++) {
        }
        *tab = '\0';
        w16_text("text", text);
        w16_flush();
    }
}

static void changed(const char *tag, HWND hwnd)
{
    HMENU menu = GetSystemMenu(hwnd, FALSE);

    w16_line(tag);
    w16_hex("state", GetMenuState(menu, SC_TASKLIST, MF_BYCOMMAND), 4);
    w16_dec("modify", ModifyMenu(menu, SC_TASKLIST, MF_BYCOMMAND | MF_STRING, 0x1230, "Mine"));
    w16_dec("change", ChangeMenu(menu, SC_TASKLIST, "Mine", 0x1230, MF_CHANGE));
    w16_dec("other", ModifyMenu(menu, 0x5550, MF_BYCOMMAND | MF_STRING, 0x1230, "Mine"));
    w16_hex("then", GetMenuState(menu, 0x1230, MF_BYCOMMAND), 4);
    w16_dec("enable", EnableMenuItem(menu, SC_TASKLIST, MF_BYCOMMAND | MF_ENABLED));
    w16_dec("remove", RemoveMenu(menu, SC_TASKLIST, MF_BYCOMMAND));
    w16_dec("count", GetMenuItemCount(menu));
    w16_flush();
}

int w16_main(void)
{
    HINSTANCE instance = (HINSTANCE) w16_init[5];
    static CLIENTCREATESTRUCT client;
    static MDICREATESTRUCT create;
    WNDCLASS wc;
    HWND frame, inner, child;

    wc.style = 0;
    wc.lpfnWndProc = window_proc;
    wc.cbClsExtra = 0;
    wc.cbWndExtra = 0;
    wc.hInstance = instance;
    wc.hIcon = LoadIcon(NULL, IDI_APPLICATION);
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = GetStockObject(WHITE_BRUSH);
    wc.lpszMenuName = NULL;
    wc.lpszClassName = "W16SYSMN";
    RegisterClass(&wc);
    wc.lpfnWndProc = child_proc;
    wc.lpszClassName = "W16SYSCH";
    RegisterClass(&wc);
    frame = CreateWindow("W16SYSMN", "frame", WS_OVERLAPPEDWINDOW, 20, 20, 400, 300, NULL, NULL, instance, NULL);
    client.idFirstChild = 500;
    inner = CreateWindow("MDICLIENT", NULL, WS_CHILD | WS_VISIBLE, 0, 0, 390, 270, frame, NULL, instance,
                         (LPSTR) &client);
    create.szClass = "W16SYSCH";
    create.szTitle = "child";
    create.hOwner = instance;
    create.x = create.y = 10;
    create.cx = 200;
    create.cy = 100;
    child = (HWND) SendMessage(inner, WM_MDICREATE, 0, (LPARAM) (LPSTR) &create);
    entries("window", frame, 1);
    entries("child", child, 0);
    changed("changed", frame);
    changed("changedchild", child);
    DestroyWindow(frame);
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
