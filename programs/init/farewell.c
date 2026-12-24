/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

/*
 * The last screen of a shut down: black, with one line that says the computer
 * can be turned off. A machine whose power stays on keeps showing what was
 * there last, and a desktop that stands still looks like a crash. The words
 * are mine; Windows 95 shows a picture with its own. USER32 and GDI32 are
 * loaded only here, as in dialog.c: without a window system nothing is shown.
 */

#include "init.h"

#define FAREWELL_TEXT "You can turn off your computer now."

#define SM_CXSCREEN 0
#define SM_CYSCREEN 1

#define WS_POPUP 0x80000000UL
#define WS_EX_TOPMOST 0x00000008UL
#define SS_BLACKRECT 0x00000004UL

#define TEXT_HEIGHT 24
#define TEXT_WEIGHT 400
#define COLOR_OF_TEXT 0x00FFFFFFUL
#define COLOR_BEHIND 0x00000000UL

typedef int(WINAPI *GetSystemMetricsProcedure)(int nIndex);
typedef HWND(WINAPI *CreateWindowExAProcedure)(DWORD dwExStyle, const char *lpClassName,
                                               const char *lpWindowName, DWORD dwStyle, int X,
                                               int Y, int nWidth, int nHeight, HWND hWndParent,
                                               HMENU hMenu, HINSTANCE hInstance, void *lpParam);
typedef BOOL(WINAPI *UpdateWindowProcedure)(HWND hWnd);
typedef int(WINAPI *ShowCursorProcedure)(BOOL bShow);
typedef HDC(WINAPI *GetDCProcedure)(HWND hWnd);
typedef int(WINAPI *ReleaseDCProcedure)(HWND hWnd, HDC hDC);
typedef int(WINAPI *DrawTextAProcedure)(HDC hDC, const char *lpString, int nCount, RECT *lpRect,
                                        UINT uFormat);
typedef HANDLE(WINAPI *CreateFontAProcedure)(int, int, int, int, int, DWORD, DWORD, DWORD, DWORD,
                                             DWORD, DWORD, DWORD, DWORD, const char *);
typedef HANDLE(WINAPI *SelectObjectProcedure)(HDC hdc, HANDLE hgdiobj);
typedef DWORD(WINAPI *SetColorProcedure)(HDC hdc, DWORD crColor);

void farewell_show(void)
{
    HINSTANCE user32 = LoadLibraryA("USER32.DLL");
    HINSTANCE gdi32 = LoadLibraryA("GDI32.DLL");

    if (user32 == 0 || gdi32 == 0) {
        return;
    }

    GetSystemMetricsProcedure metrics =
        (GetSystemMetricsProcedure) GetProcAddress(user32, "GetSystemMetrics");
    CreateWindowExAProcedure create =
        (CreateWindowExAProcedure) GetProcAddress(user32, "CreateWindowExA");
    UpdateWindowProcedure update = (UpdateWindowProcedure) GetProcAddress(user32, "UpdateWindow");
    ShowCursorProcedure show_cursor = (ShowCursorProcedure) GetProcAddress(user32, "ShowCursor");
    GetDCProcedure get_dc = (GetDCProcedure) GetProcAddress(user32, "GetDC");
    ReleaseDCProcedure release_dc = (ReleaseDCProcedure) GetProcAddress(user32, "ReleaseDC");
    DrawTextAProcedure draw_text = (DrawTextAProcedure) GetProcAddress(user32, "DrawTextA");
    CreateFontAProcedure create_font = (CreateFontAProcedure) GetProcAddress(gdi32, "CreateFontA");
    SelectObjectProcedure select = (SelectObjectProcedure) GetProcAddress(gdi32, "SelectObject");
    SetColorProcedure text_color = (SetColorProcedure) GetProcAddress(gdi32, "SetTextColor");
    SetColorProcedure back_color = (SetColorProcedure) GetProcAddress(gdi32, "SetBkColor");

    if (metrics == 0 || create == 0 || update == 0 || show_cursor == 0 || get_dc == 0 ||
        release_dc == 0 || draw_text == 0 || create_font == 0 || select == 0 || text_color == 0 ||
        back_color == 0) {
        return;
    }

    RECT screen = {0, 0, metrics(SM_CXSCREEN), metrics(SM_CYSCREEN)};
    HWND window = create(WS_EX_TOPMOST, "STATIC", "", WS_POPUP | WS_VISIBLE | SS_BLACKRECT, 0, 0,
                         screen.right, screen.bottom, 0, 0, GetModuleHandleA(0), 0);

    if (window == 0) {
        return;
    }
    update(window);
    show_cursor(FALSE);

    HDC dc = get_dc(window);

    select(dc,
           create_font(TEXT_HEIGHT, 0, 0, 0, TEXT_WEIGHT, 0, 0, 0, 0, 0, 0, 0, 0, "MS Sans Serif"));
    text_color(dc, COLOR_OF_TEXT);
    back_color(dc, COLOR_BEHIND);
    draw_text(dc, FAREWELL_TEXT, -1, &screen, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    release_dc(window, dc);
}
