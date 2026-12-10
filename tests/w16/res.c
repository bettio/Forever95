/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A 16-bit program's own icon and cursor, from its resources (res.icon and
 * res.cursor, drawn as character art): each load answers one handle, kept
 * through DestroyIcon; DrawIcon draws them into a memory DC whose pixels
 * are read back; a missing name answers 0; IDI_ and IDC_ numbers give the
 * system's own. And FindResource answers its place 40 times over. Then its
 * bitmap (res.bitmap) read back by pixel, and its menu: its class's, on a
 * window made with none, walked, checked, enabled and set again.
 */
#include "kit.h"

/* windows.h names it only under OEMRESOURCE, which the kit does not define. */
#define OBM_CLOSE_NUMBER 32754

const char w16_name[] = "W16RES";

LRESULT FAR PASCAL __export W16ResProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    return DefWindowProc(hwnd, msg, wp, lp);
}

static void bitmap(HINSTANCE instance, HDC dc)
{
    HBITMAP picture = LoadBitmap(instance, MAKEINTRESOURCE(3));
    HGDIOBJ old;
    BITMAP shape;

    GetObject(picture, sizeof(shape), &shape);
    old = SelectObject(dc, picture);
    w16_line("bitmap");
    w16_dec("loaded", picture != NULL);
    w16_dec("width", shape.bmWidth);
    w16_dec("height", shape.bmHeight);
    w16_flush();
    w16_line("bitmap_pixels");
    w16_hex("top_left", GetPixel(dc, 0, 0), 8);
    w16_hex("top_right", GetPixel(dc, 7, 0), 8);
    w16_hex("bottom_left", GetPixel(dc, 0, 3), 8);
    w16_hex("bottom_right", GetPixel(dc, 7, 3), 8);
    w16_dec("system", LoadBitmap(NULL, MAKEINTRESOURCE(OBM_CLOSE_NUMBER)) != NULL);
    w16_flush();
    SelectObject(dc, old);
    DeleteObject(picture);
}

static void menu(HINSTANCE instance)
{
    static char text[32];
    WNDCLASS wc;
    HWND hwnd;
    HMENU bar;
    HMENU popup;
    HMENU loaded;

    wc.style = 0;
    wc.lpfnWndProc = W16ResProc;
    wc.cbClsExtra = 0;
    wc.cbWndExtra = 0;
    wc.hInstance = instance;
    wc.hIcon = LoadIcon(instance, MAKEINTRESOURCE(1));
    wc.hCursor = LoadCursor(instance, MAKEINTRESOURCE(2));
    wc.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    wc.lpszMenuName = MAKEINTRESOURCE(4);
    wc.lpszClassName = "W16RES";
    RegisterClass(&wc);
    hwnd = CreateWindow("W16RES", "Resources", WS_OVERLAPPEDWINDOW, 0, 0, 200, 100, NULL, NULL,
                        instance, NULL);
    bar = GetMenu(hwnd);
    popup = GetSubMenu(bar, 0);
    w16_line("menu");
    w16_dec("class_menu", bar != NULL);
    w16_dec("bar_items", GetMenuItemCount(bar));
    w16_dec("popup_items", GetMenuItemCount(popup));
    w16_dec("first_id", GetMenuItemID(popup, 0));
    w16_dec("separator_id", GetMenuItemID(popup, 1));
    w16_dec("popup_id", (int) GetMenuItemID(bar, 0));
    w16_dec("length", GetMenuString(bar, 0, text, sizeof(text), MF_BYPOSITION));
    w16_text("text", text);
    w16_flush();
    w16_line("menu_state");
    w16_hex("checked", GetMenuState(popup, 102, MF_BYCOMMAND), 4);
    w16_hex("was_checked", CheckMenuItem(popup, 102, MF_BYCOMMAND | MF_UNCHECKED), 4);
    w16_hex("unchecked", GetMenuState(popup, 102, MF_BYCOMMAND), 4);
    w16_hex("was_grayed", EnableMenuItem(bar, 103, MF_BYCOMMAND | MF_ENABLED), 4);
    DrawMenuBar(hwnd);
    loaded = LoadMenu(instance, MAKEINTRESOURCE(4));
    w16_dec("set", SetMenu(hwnd, loaded));
    w16_dec("is_set", GetMenu(hwnd) == loaded);
    w16_dec("destroyed", DestroyMenu(bar));
    GetClassInfo(instance, "W16RES", &wc);
    w16_dec("class_info", wc.lpszMenuName == MAKEINTRESOURCE(4));
    w16_flush();
    DestroyWindow(hwnd);
}

int w16_main(void)
{
    HINSTANCE instance = (HINSTANCE) w16_init[5];
    HICON icon = LoadIcon(instance, MAKEINTRESOURCE(1));
    HCURSOR cursor = LoadCursor(instance, MAKEINTRESOURCE(2));
    HDC screen = GetDC(NULL);
    HDC dc = CreateCompatibleDC(screen);
    HBITMAP surface = CreateBitmap(40, 40, 1, 32, NULL);
    HGDIOBJ old = SelectObject(dc, surface);
    HRSRC first;
    int same = 0;
    int i;

    w16_line("icon");
    w16_dec("loaded", icon != NULL);
    w16_dec("same", LoadIcon(instance, MAKEINTRESOURCE(1)) == icon);
    w16_dec("missing", LoadIcon(instance, "NOSUCH") == NULL);
    w16_dec("system", LoadIcon(NULL, IDI_APPLICATION) != NULL);
    BitBlt(dc, 0, 0, 40, 40, NULL, 0, 0, WHITENESS);
    w16_dec("drawn", DrawIcon(dc, 4, 4, icon));
    w16_flush();
    w16_line("icon_pixels");
    w16_hex("corner", GetPixel(dc, 4, 4), 8);
    w16_hex("edge", GetPixel(dc, 12, 12), 8);
    w16_hex("middle", GetPixel(dc, 20, 20), 8);
    w16_hex("outside", GetPixel(dc, 38, 38), 8);
    w16_dec("destroyed", DestroyIcon(icon));
    w16_dec("kept", LoadIcon(instance, MAKEINTRESOURCE(1)) == icon);
    w16_flush();

    w16_line("cursor");
    w16_dec("loaded", cursor != NULL);
    w16_dec("same", LoadCursor(instance, MAKEINTRESOURCE(2)) == cursor);
    w16_dec("system", LoadCursor(NULL, IDC_ARROW) != NULL);
    BitBlt(dc, 0, 0, 40, 40, NULL, 0, 0, BLACKNESS);
    w16_dec("drawn", DrawIcon(dc, 0, 0, cursor));
    w16_hex("white", GetPixel(dc, 3, 4), 8);
    w16_hex("clear", GetPixel(dc, 20, 20), 8);
    w16_flush();

    first = FindResource(instance, MAKEINTRESOURCE(1), RT_GROUP_ICON);
    for (i = 0; i < 40; i++) {
        same += FindResource(instance, MAKEINTRESOURCE(1), RT_GROUP_ICON) == first;
    }
    w16_line("find");
    w16_dec("found", first != NULL);
    w16_dec("same", same);
    w16_flush();

    bitmap(instance, dc);
    menu(instance);

    SelectObject(dc, old);
    DeleteObject(surface);
    DeleteDC(dc);
    ReleaseDC(NULL, screen);
    return 16;
}
