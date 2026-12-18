/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

/*
 * Screen Saver and Appearance (ADR-408): drawn as V1 traced Windows 95's
 * (SHOTSDP DP02, DP03), every control grayed in their templates, as screen
 * savers and colour schemes are not built. Their combo boxes show what Windows
 * 95's showed first: no screen saver, and the standard scheme and its Desktop
 * item. Appearance's preview draws a window of our own over the desktop.
 */

#include "desk.h"

#define WM_ERASEBKGND 0x0014U
#define ID_SAVERS 1000
#define ID_SCHEMES 1400
#define ID_ITEMS 1403
#define COLOR_BACKGROUND 1
#define COLOR_ACTIVECAPTION 2
#define COLOR_INACTIVECAPTION 3
#define COLOR_CAPTIONTEXT 9
#define COLOR_INACTIVECAPTIONTEXT 19
#define COLOR_3DDKSHADOW 21
#define CS_GLOBALCLASS 0x4000U

static void one_item(HWND page, int id, const char *text)
{
    HWND box = GetDlgItem(page, id);

    if (box != 0) {
        SendMessageA(box, CB_ADDSTRING, 0, (LPARAM) text);
        SendMessageA(box, CB_SETCURSEL, 0, 0);
    }
}

BOOL WINAPI desk_grayed_page(HWND page, UINT message, WPARAM wparam, LPARAM lparam)
{
    (void) wparam;
    (void) lparam;
    if (message == WM_INITDIALOG) {
        one_item(page, ID_SAVERS, "(None)");
        one_item(page, ID_SCHEMES, "Windows Standard");
        one_item(page, ID_ITEMS, "Desktop");
        return TRUE;
    }

    return FALSE;
}

static void fill(HDC dc, int left, int top, int right, int bottom, int colour)
{
    RECT rect = {left, top, right, bottom};

    FillRect(dc, &rect, GetSysColorBrush(colour));
}

/* A window of our own: a frame, a caption in @p caption's colour and its text, a client. */
static void sample_window(HDC dc, int left, int top, int right, int bottom, int caption,
                          int caption_text, const char *title)
{
    RECT frame = {left, top, right, bottom};
    int length = 0;

    DrawEdge(dc, &frame, 0x0005 /* EDGE_RAISED */, 0x000F /* BF_RECT */);
    fill(dc, left + 2, top + 2, right - 2, bottom - 2, COLOR_3DFACE);
    fill(dc, left + 3, top + 3, right - 3, top + 21, caption);
    while (title[length] != '\0') {
        length++;
    }
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, GetSysColor(caption_text));
    TextOutA(dc, left + 6, top + 5, title, length);
    fill(dc, left + 4, top + 24, right - 4, bottom - 4, COLOR_WINDOW);
}

static LRESULT WINAPI look_procedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_ERASEBKGND) {
        return 1;
    }
    if (message == WM_PAINT) {
        PAINTSTRUCT ps;
        RECT client;
        HDC dc = BeginPaint(window, &ps);
        HGDIOBJ old = SelectObject(dc, (HGDIOBJ) SendMessageA(GetParent(window), WM_GETFONT, 0, 0));

        GetClientRect(window, &client);
        fill(dc, 0, 0, client.right, client.bottom, COLOR_BACKGROUND);
        sample_window(dc, 10, 10, client.right - 30, client.bottom - 40, COLOR_INACTIVECAPTION,
                      COLOR_INACTIVECAPTIONTEXT, "Inactive Window");
        sample_window(dc, 20, 36, client.right - 10, client.bottom - 10, COLOR_ACTIVECAPTION,
                      COLOR_CAPTIONTEXT, "Active Window");
        SetTextColor(dc, GetSysColor(COLOR_WINDOWTEXT));
        TextOutA(dc, 28, 66, "Window Text", 11);
        SelectObject(dc, old);
        EndPaint(window, &ps);
        return 0;
    }

    return DefWindowProcA(window, message, wparam, lparam);
}

BOOL desk_register_look(void)
{
    WNDCLASSA look_class;

    for (unsigned long at = 0; at < sizeof(look_class); at++) {
        ((char *) &look_class)[at] = 0;
    }
    look_class.style = CS_GLOBALCLASS;
    look_class.lpfnWndProc = look_procedure;
    look_class.hInstance = desk_instance;
    look_class.hCursor = LoadCursorA(0, IDC_ARROW);
    look_class.lpszClassName = "LookPreview";

    return RegisterClassA(&look_class) != 0 ||
           GetClassInfoA(desk_instance, "LookPreview", &look_class);
}
