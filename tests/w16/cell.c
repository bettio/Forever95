/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * What Windows 95's FreeCell asks of KERNEL, USER and GDI past Solitaire:
 * KERNEL's registry calls, a key made, its values set, read, listed and
 * deleted, as FreeCell keeps its statistics; SystemParametersInfo's work
 * area and non-client metrics; FlashWindow; an information context of the
 * display; and regions set and combined.
 */
#include "kit.h"

#include <shellapi.h>

const char w16_name[] = "W16CELL";

/* Windows 95's 16-bit headers have the roots past HKEY_CLASSES_ROOT; Open Watcom's do not. */
#define W16_HKEY_CURRENT_USER ((HKEY) 0x80000001L)
#define W16_SPI_GETWORKAREA 48
#define W16_SPI_GETNONCLIENTMETRICS 41
#define W16_REG_BINARY 3

LONG WINAPI RegQueryValueEx(HKEY, LPCSTR, LPDWORD, LPDWORD, LPBYTE, LPDWORD);
LONG WINAPI RegSetValueEx(HKEY, LPCSTR, DWORD, DWORD, const BYTE FAR *, DWORD);
LONG WINAPI RegDeleteValue(HKEY, LPCSTR);
LONG WINAPI RegFlushKey(HKEY);
LONG WINAPI RegEnumValue(HKEY, DWORD, LPSTR, LPDWORD, LPDWORD, LPDWORD, LPBYTE, LPDWORD);

static char text[64];
static BYTE metrics[340];

LRESULT FAR PASCAL __export W16CellWnd(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    return DefWindowProc(hwnd, msg, wp, lp);
}

static void registry_line(void)
{
    HKEY key = 0;
    HKEY again = 0;
    DWORD won = 7;
    DWORD read = 0;
    DWORD type = 0;
    DWORD size = sizeof(read);
    DWORD name_size = sizeof(text);
    LONG text_size = sizeof(text);

    w16_line("registry");
    w16_dec("created", RegCreateKey(W16_HKEY_CURRENT_USER, "Software\\W16Cell", &key));
    w16_dec("set", RegSetValueEx(key, "won", 0, W16_REG_BINARY, (const BYTE FAR *) &won, sizeof(won)));
    w16_dec("queried", RegQueryValueEx(key, "won", NULL, &type, (LPBYTE) &read, &size));
    w16_dec("type", (long) type);
    w16_dec("size", (long) size);
    w16_dec("won", (long) read);
    w16_flush();
    w16_line("registry_list");
    w16_dec("listed", RegEnumValue(key, 0, text, &name_size, NULL, NULL, NULL, NULL));
    w16_text("name", text);
    w16_dec("default_set", RegSetValue(key, NULL, REG_SZ, "cards", 5));
    w16_dec("default_read", RegQueryValue(key, NULL, text, &text_size));
    w16_text("default", text);
    w16_flush();
    w16_line("registry_end");
    w16_dec("deleted", RegDeleteValue(key, "won"));
    w16_dec("gone", RegQueryValueEx(key, "won", NULL, &type, (LPBYTE) &read, &size));
    w16_dec("flushed", RegFlushKey(key));
    w16_dec("closed", RegCloseKey(key));
    w16_dec("opened", RegOpenKey(W16_HKEY_CURRENT_USER, "Software\\W16Cell", &again));
    w16_dec("first_key", RegEnumKey(W16_HKEY_CURRENT_USER, 0, text, sizeof(text)));
    RegCloseKey(again);
    w16_dec("key_deleted", RegDeleteKey(W16_HKEY_CURRENT_USER, "Software\\W16Cell"));
    w16_dec("classes", RegOpenKey(HKEY_CLASSES_ROOT, "W16CellNone", &again));
    w16_flush();
}

static void system_line(HWND hwnd)
{
    RECT area;
    DWORD size = sizeof(metrics);

    *(DWORD *) metrics = size;
    w16_line("system");
    w16_dec("area", SystemParametersInfo(W16_SPI_GETWORKAREA, 0, &area, 0));
    w16_dec("left", area.left);
    w16_dec("top", area.top);
    w16_dec("right", area.right);
    w16_dec("bottom", area.bottom);
    w16_dec("metrics", SystemParametersInfo(W16_SPI_GETNONCLIENTMETRICS, sizeof(metrics), metrics, 0));
    w16_text("menu_face", (LPCSTR) &metrics[160 + 28]);
    w16_dec("flashed", FlashWindow(hwnd, TRUE));
    w16_flush();
}

static void gdi_line(void)
{
    HDC ic = CreateIC("DISPLAY", NULL, NULL, NULL);
    HRGN one = CreateRectRgn(0, 0, 10, 10);
    HRGN two = CreateRectRgn(0, 0, 1, 1);
    HRGN both = CreateRectRgn(0, 0, 0, 0);

    w16_line("gdi");
    w16_dec("ic", ic != NULL);
    w16_dec("planes", GetDeviceCaps(ic, PLANES));
    w16_dec("deleted", DeleteDC(ic));
    SetRectRgn(two, 5, 5, 20, 20);
    w16_dec("combined", CombineRgn(both, one, two, RGN_OR));
    w16_dec("intersected", CombineRgn(both, one, two, RGN_AND));
    w16_flush();
    DeleteObject(one);
    DeleteObject(two);
    DeleteObject(both);
}

int w16_main(void)
{
    HINSTANCE instance = (HINSTANCE) w16_init[5];
    WNDCLASS wc;
    HWND hwnd;

    wc.style = 0;
    wc.lpfnWndProc = W16CellWnd;
    wc.cbClsExtra = 0;
    wc.cbWndExtra = 0;
    wc.hInstance = instance;
    wc.hIcon = NULL;
    wc.hCursor = NULL;
    wc.hbrBackground = NULL;
    wc.lpszMenuName = NULL;
    wc.lpszClassName = "W16CELL";
    RegisterClass(&wc);
    hwnd = CreateWindow("W16CELL", "W16CELL", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 0, 0, 200, 100,
                        NULL, NULL, instance, NULL);
    registry_line();
    system_line(hwnd);
    gdi_line();
    DestroyWindow(hwnd);
    return 17;
}
