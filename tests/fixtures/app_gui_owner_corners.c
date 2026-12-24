/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * An owner-drawn button, list box and drop-down list painted again in two
 * opposite corners alone, as a window that moves off them leaves them: what
 * the control lays before its owner draws goes no further than the owner can,
 * so what the owner drew between the corners stays. It reports what it found
 * in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    unsigned long style;
    void *lpfnWndProc;
    int cbClsExtra;
    int cbWndExtra;
    void *hInstance;
    void *hIcon;
    void *hCursor;
    void *hbrBackground;
    const char *lpszMenuName;
    const char *lpszClassName;
} WNDCLASSA;

typedef struct
{
    long left;
    long top;
    long right;
    long bottom;
} RECT;

typedef struct
{
    unsigned int CtlType;
    unsigned int CtlID;
    unsigned int itemID;
    unsigned int itemAction;
    unsigned int itemState;
    void *hwndItem;
    void *hDC;
    RECT rcItem;
    unsigned long itemData;
} DRAWITEMSTRUCT;

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                    unsigned int wParam, long lParam);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                  long lParam);
__declspec(dllimport) int __stdcall UpdateWindow(void *hWnd);
__declspec(dllimport) int __stdcall InvalidateRgn(void *hWnd, void *hRgn, int bErase);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) int __stdcall FillRect(void *hDC, const RECT *lprc, void *hbr);
__declspec(dllimport) int __stdcall GetClientRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) void *__stdcall CreateRectRgn(int x1, int y1, int x2, int y2);
__declspec(dllimport) int __stdcall CombineRgn(void *hrgnDst, void *hrgnSrc1, void *hrgnSrc2,
                                               int iMode);
__declspec(dllimport) void *__stdcall CreateSolidBrush(unsigned long color);
__declspec(dllimport) int __stdcall DeleteObject(void *ho);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int x, int y);

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define BS_OWNERDRAW 0x000BUL
#define LBS_OWNERDRAWFIXED 0x0010UL
#define LBS_NOINTEGRALHEIGHT 0x0100UL
#define CBS_DROPDOWNLIST 0x0003UL
#define CBS_OWNERDRAWFIXED 0x0010UL
#define WM_DRAWITEM 0x002BU
#define LB_ADDSTRING 0x0180U
#define CB_ADDSTRING 0x0143U
#define CB_SETCURSEL 0x014EU
#define RGN_OR 2
/* The owner's two colours, the second for what it draws after the first paint. */
#define FIRST_COLOR 0x0000C0UL
#define SECOND_COLOR 0x00C000UL
#define CORNER 6

static void *brush;

static long __stdcall window_proc(void *window, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    if (message == WM_DRAWITEM) {
        const DRAWITEMSTRUCT *item = (const DRAWITEMSTRUCT *) lparam;

        FillRect(item->hDC, &item->rcItem, brush);
        return 1;
    }

    return DefWindowProcA(window, message, wparam, lparam);
}

/*
 * Two opposite corners of the control are painted again, in the second
 * colour: they show it, and between them the first is still there.
 */
static int keeps_middle(void *control, void *first, void *second, int left, int top, int right,
                        int bottom)
{
    void *region = CreateRectRgn(left, top, left + CORNER, top + CORNER);
    void *corner = CreateRectRgn(right - CORNER, bottom - CORNER, right, bottom);
    void *dc;
    int kept;

    brush = first;
    InvalidateRgn(control, 0, 1);
    UpdateWindow(control);

    CombineRgn(region, region, corner, RGN_OR);
    brush = second;
    InvalidateRgn(control, region, 1);
    UpdateWindow(control);
    DeleteObject(region);
    DeleteObject(corner);

    dc = GetDC(control);
    kept = GetPixel(dc, left + CORNER / 2, top + CORNER / 2) == SECOND_COLOR &&
           GetPixel(dc, right - CORNER / 2, bottom - CORNER / 2) == SECOND_COLOR &&
           GetPixel(dc, (left + right) / 2, (top + bottom) / 2) == FIRST_COLOR &&
           GetPixel(dc, right - CORNER / 2, top + 1) == FIRST_COLOR;
    ReleaseDC(control, dc);

    return kept;
}

void mainCRTStartup(void)
{
    static WNDCLASSA window_class;
    unsigned long checks = 0;
    void *instance = GetModuleHandleA(0);
    void *first = CreateSolidBrush(FIRST_COLOR);
    void *second = CreateSolidBrush(SECOND_COLOR);
    void *parent;
    void *button;
    void *list;
    void *combo;
    RECT client;

    brush = first;
    window_class.lpfnWndProc = (void *) window_proc;
    window_class.hInstance = instance;
    window_class.lpszClassName = "OwnerCorners";
    RegisterClassA(&window_class);
    parent = CreateWindowExA(0, "OwnerCorners", "corners", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 40, 40,
                             400, 300, 0, 0, instance, 0);
    button = CreateWindowExA(0, "BUTTON", "button", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 10, 10,
                             100, 40, parent, (void *) 1, instance, 0);
    list = CreateWindowExA(0, "LISTBOX", "",
                           WS_CHILD | WS_VISIBLE | LBS_OWNERDRAWFIXED | LBS_NOINTEGRALHEIGHT, 130,
                           10, 100, 80, parent, (void *) 2, instance, 0);
    combo = CreateWindowExA(0, "COMBOBOX", "",
                            WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | CBS_OWNERDRAWFIXED, 250, 10,
                            100, 80, parent, (void *) 3, instance, 0);
    SendMessageA(list, LB_ADDSTRING, 0, (long) "one");
    SendMessageA(list, LB_ADDSTRING, 0, (long) "two");
    SendMessageA(combo, CB_ADDSTRING, 0, (long) "one");
    SendMessageA(combo, CB_SETCURSEL, 0, 0);
    UpdateWindow(parent);

    GetClientRect(button, &client);
    if (keeps_middle(button, first, second, 0, 0, (int) client.right, (int) client.bottom)) {
        checks |= APP_CORNERS_BUTTON;
    }
    /* The two rows, not the ground below them, which is the box's own. */
    if (keeps_middle(list, first, second, 0, 0, 100, 24)) {
        checks |= APP_CORNERS_LIST;
    }
    /* The field, left of the arrow and inside the edge. */
    GetClientRect(combo, &client);
    if (keeps_middle(combo, first, second, 4, 4, (int) client.right - 20,
                     (int) client.bottom - 4)) {
        checks |= APP_CORNERS_COMBO;
    }

    DestroyWindow(parent);
    DeleteObject(first);
    DeleteObject(second);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
