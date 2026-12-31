/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A menu from a template in the program's memory; Windows 2's ChangeMenu, by
 * each thing it does; the pictures of an item's check mark; and EndMenu, with
 * no menu open and from a timer while one is.
 */
#include "kit.h"

const char w16_name[] = "W16MENUM";

/* This kit's windows.h lacks it. */
void WINAPI EndMenu(void);

static int fired;
static int in_menu;
static HINSTANCE instance;

static void items(const char *tag, HMENU menu)
{
    char key[8];
    char text[24];
    int count = GetMenuItemCount(menu);
    int at;

    w16_line(tag);
    w16_dec("count", count);
    for (at = 0; at < count && at < 6; at++) {
        text[0] = '\0';
        GetMenuString(menu, at, text, sizeof(text), MF_BYPOSITION);
        wsprintf(key, "%d", at);
        w16_text(key, text);
        w16_hex("id", GetMenuItemID(menu, at), 4);
        w16_hex("s", GetMenuState(menu, at, MF_BYPOSITION), 4);
    }
    w16_flush();
}

static BYTE template[80];
static int length;

static void put_word(WORD value)
{
    template[length++] = LOBYTE(value);
    template[length++] = HIBYTE(value);
}

static void put_text(const char *text)
{
    lstrcpy((LPSTR) template + length, text);
    length += lstrlen(text) + 1;
}

/* "File" with "Open" and, checked, "Close" in it; a line; "Help", grayed, the last. */
static HMENU from_template(void)
{
    put_word(0);
    put_word(0);
    put_word(MF_POPUP);
    put_text("&File");
    put_word(0);
    put_word(101);
    put_text("Open");
    put_word(MF_CHECKED | MF_END);
    put_word(102);
    put_text("Close");
    put_word(0);
    put_word(0);
    put_text("");
    put_word(MF_GRAYED | MF_END);
    put_word(103);
    put_text("Help");

    return LoadMenuIndirect(template);
}

static void changes(void)
{
    HMENU menu = CreateMenu();
    HMENU popup = CreatePopupMenu();

    w16_line("change");
    w16_dec("append", ChangeMenu(menu, 0, "one", 1, MF_APPEND));
    w16_dec("append2", ChangeMenu(menu, 0, "three", 3, MF_APPEND | MF_GRAYED));
    w16_dec("insert", ChangeMenu(menu, 3, "two", 2, MF_INSERT));
    w16_dec("insert_at", ChangeMenu(menu, 0, "nought", 9, MF_INSERT | MF_BYPOSITION));
    w16_flush();
    items("added", menu);
    w16_line("changed");
    w16_dec("modify", ChangeMenu(menu, 2, "TWO", 22, MF_CHANGE | MF_CHECKED));
    w16_dec("modify_at", ChangeMenu(menu, 0, "0", 90, MF_CHANGE | MF_BYPOSITION));
    w16_dec("nothing", ChangeMenu(menu, 77, "x", 78, MF_CHANGE));
    w16_flush();
    items("now", menu);
    w16_line("less");
    w16_dec("delete", ChangeMenu(menu, 1, NULL, 0, MF_DELETE));
    w16_dec("delete_at", ChangeMenu(menu, 0, NULL, 0, MF_DELETE | MF_BYPOSITION));
    w16_dec("popup", ChangeMenu(menu, 0, "more", (WORD) popup, MF_APPEND | MF_POPUP));
    w16_flush();
    items("left", menu);
    w16_line("removed");
    w16_dec("remove", ChangeMenu(menu, 2, NULL, 2, MF_REMOVE | MF_BYPOSITION));
    w16_dec("lives", IsMenu(popup));
    w16_dec("by_id", ChangeMenu(menu, 5, NULL, 22, MF_REMOVE));
    w16_dec("nothing", ChangeMenu(menu, 0, NULL, 78, MF_REMOVE));
    w16_dec("count", GetMenuItemCount(menu));
    w16_flush();
    w16_line("both");
    w16_dec("delete", ChangeMenu(menu, 0, "x", 78, MF_CHANGE | MF_DELETE | MF_BYPOSITION));
    w16_dec("count", GetMenuItemCount(menu));
    w16_flush();
    DestroyMenu(popup);
    DestroyMenu(menu);
}

static void marks(void)
{
    HMENU menu = CreatePopupMenu();
    HBITMAP on = CreateBitmap(13, 13, 1, 1, NULL);

    AppendMenu(menu, MF_STRING, 5, "five");
    w16_line("marks");
    w16_dec("both", SetMenuItemBitmaps(menu, 5, MF_BYCOMMAND, on, on));
    w16_dec("one", SetMenuItemBitmaps(menu, 0, MF_BYPOSITION, NULL, on));
    w16_dec("none", SetMenuItemBitmaps(menu, 0, MF_BYPOSITION, NULL, NULL));
    w16_dec("no_item", SetMenuItemBitmaps(menu, 6, MF_BYCOMMAND, on, on));
    w16_dec("no_menu", SetMenuItemBitmaps(NULL, 5, MF_BYCOMMAND, on, on));
    w16_flush();
    DestroyMenu(menu);
    DeleteObject(on);
}

LRESULT FAR PASCAL __export W16MenuProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_INITMENUPOPUP) {
        in_menu = 1;
    }
    if (msg == WM_TIMER) {
        KillTimer(hwnd, wp);
        fired++;
        EndMenu();
        return 0;
    }

    return DefWindowProc(hwnd, msg, wp, lp);
}

/* How many keys the window heard since. */
static int keys(HWND hwnd)
{
    MSG msg;
    int heard = 0;

    while (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE)) {
        heard += msg.message == WM_KEYDOWN || msg.message == WM_SYSKEYDOWN || msg.message == WM_CHAR;
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    return heard + (GetActiveWindow() != hwnd ? 100 : 0);
}

static void ends(void)
{
    HWND hwnd = CreateWindow("W16Menu", "m", WS_POPUP | WS_CAPTION | WS_VISIBLE, 50, 50, 200, 100,
                             NULL, NULL, instance, NULL);
    HMENU menu = CreatePopupMenu();
    HMENU deeper = CreatePopupMenu();

    AppendMenu(deeper, MF_STRING, 7, "seven");
    AppendMenu(menu, MF_STRING, 5, "five");
    AppendMenu(menu, MF_POPUP, (UINT) deeper, "deeper");
    SetActiveWindow(hwnd);
    EndMenu();
    w16_line("no_menu_open");
    w16_dec("keys", keys(hwnd));
    w16_dec("in_menu", in_menu);
    w16_flush();
    SetTimer(hwnd, 1, 200, NULL);
    w16_line("ended");
    w16_dec("answer", TrackPopupMenu(menu, 0, 60, 60, 0, hwnd, NULL));
    w16_dec("fired", fired);
    w16_dec("in_menu", in_menu);
    w16_dec("keys", keys(hwnd));
    w16_flush();
    DestroyMenu(menu);
    DestroyWindow(hwnd);
}

int w16_main(void)
{
    WNDCLASS wc = {0};
    HMENU menu = from_template();

    instance = (HINSTANCE) w16_init[5];
    items("template", menu);
    items("popup", GetSubMenu(menu, 0));
    DestroyMenu(menu);
    changes();
    marks();
    wc.lpfnWndProc = W16MenuProc;
    wc.hInstance = instance;
    wc.lpszClassName = "W16Menu";
    RegisterClass(&wc);
    ends();
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
