/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Tabs in a list box's items. An LBS_USETABSTOPS box draws what follows a
 * tab at the next stop: one every 32 quarters of its face's average width
 * until LB_SETTABSTOPS, which it answers TRUE, sets others, and none of it
 * when the stop is past its right edge, as Windows 95's OLEDLG hides a
 * CLSID after each name. A box without the style answers FALSE. It reports
 * through its exit status (ADR-029).
 */

#include "app_checks.h"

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
    long x;
    long y;
} POINT;

typedef struct
{
    long cx;
    long cy;
} SIZE;

typedef struct
{
    long tmHeight;
    long tmAscent;
    long tmDescent;
    long tmInternalLeading;
    long tmExternalLeading;
    long tmAveCharWidth;
    long tmMaxCharWidth;
    long tmWeight;
    long tmOverhang;
    long tmDigitizedAspectX;
    long tmDigitizedAspectY;
    unsigned char tmFirstChar;
    unsigned char tmLastChar;
    unsigned char tmDefaultChar;
    unsigned char tmBreakChar;
    unsigned char tmItalic;
    unsigned char tmUnderlined;
    unsigned char tmStruckOut;
    unsigned char tmPitchAndFamily;
    unsigned char tmCharSet;
} TEXTMETRICA;

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) int __stdcall UpdateWindow(void *hWnd);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) int __stdcall ClientToScreen(void *hWnd, POINT *lpPoint);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int x, int y);
__declspec(dllimport) int __stdcall GetTextMetricsA(void *hdc, TEXTMETRICA *lptm);
__declspec(dllimport) int __stdcall GetTextExtentPoint32A(void *hdc, const char *lpString, int c,
                                                         SIZE *lpSize);

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define LBS_USETABSTOPS 0x0080UL
#define LBS_NOINTEGRALHEIGHT 0x0100UL
#define SW_SHOW 5
#define LB_ADDSTRING 0x0180
#define LB_SETTABSTOPS 0x0192
#define BLACK 0x000000UL

/* The client's left column the box's text starts at. */
#define TEXT_X 2

static long __stdcall parent_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static void *list(void *parent, unsigned long style, int y)
{
    void *box = CreateWindowExA(0, "LISTBOX", "", WS_CHILD | WS_VISIBLE | LBS_NOINTEGRALHEIGHT | style,
                                10, y, 280, 40, parent, 0, GetModuleHandleA(0), 0);

    (void) SendMessageA(box, LB_ADDSTRING, 0, (long) "A\tB");

    return box;
}

/*
 * The first column right of @p from, in the box's first row, that holds ink,
 * in the client's coordinates; -1 when none does up to its right edge.
 */
static long ink_after(void *box, long from, long height)
{
    POINT origin = {0, 0};
    void *screen = GetDC(0);
    long found = -1;
    long x;
    long y;

    (void) ClientToScreen(box, &origin);
    for (x = from; x < 280 && found < 0; x++) {
        for (y = 0; y < height; y++) {
            if (GetPixel(screen, origin.x + x, origin.y + y) == BLACK) {
                found = x;
                break;
            }
        }
    }
    (void) ReleaseDC(0, screen);

    return found;
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class = {0};
    unsigned long checks = 0;
    TEXTMETRICA metrics;
    SIZE first;
    void *window;
    void *tabbed;
    void *plain;
    void *dc;
    long past_a;
    long average;
    int stop;

    window_class.lpfnWndProc = (void *) parent_proc;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.lpszClassName = "F95_LIST_TABS";
    (void) RegisterClassA(&window_class);
    window = CreateWindowExA(0, "F95_LIST_TABS", "tabs", WS_OVERLAPPEDWINDOW, 20, 20, 320, 200, 0,
                             0, GetModuleHandleA(0), 0);
    if (window == 0) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    tabbed = list(window, LBS_USETABSTOPS, 10);
    plain = list(window, 0, 70);
    (void) ShowWindow(window, SW_SHOW);
    (void) UpdateWindow(window);

    /* The box's face is the System font, as a window DC's is. */
    dc = GetDC(tabbed);
    (void) GetTextMetricsA(dc, &metrics);
    (void) GetTextExtentPoint32A(dc, "A", 1, &first);
    (void) ReleaseDC(tabbed, dc);
    average = metrics.tmAveCharWidth;
    past_a = TEXT_X + first.cx;

    /* Until told, a stop every 32 quarters of the average width: B starts at 8 averages. */
    if (ink_after(tabbed, past_a, metrics.tmHeight) >= TEXT_X + 8 * average &&
        ink_after(tabbed, past_a, metrics.tmHeight) <= TEXT_X + 8 * average + 2) {
        checks |= APP_GUI_LISTBOX_TABS_DEFAULT;
    }

    /* One stop of 50 quarters: every 12.5 averages. */
    stop = 50;
    if (SendMessageA(tabbed, LB_SETTABSTOPS, 1, (long) &stop) == 1) {
        (void) UpdateWindow(tabbed);
        if (ink_after(tabbed, past_a, metrics.tmHeight) >= TEXT_X + 50 * average / 4 &&
            ink_after(tabbed, past_a, metrics.tmHeight) <= TEXT_X + 50 * average / 4 + 2) {
            checks |= APP_GUI_LISTBOX_TABS_SET;
        }
    }

    /* A stop past the right edge, as Windows 95's OLEDLG sets one: nothing after the tab. */
    stop = 8 * 280 / (int) average;
    if (SendMessageA(tabbed, LB_SETTABSTOPS, 1, (long) &stop) == 1) {
        (void) UpdateWindow(tabbed);
        if (ink_after(tabbed, past_a, metrics.tmHeight) < 0 &&
            ink_after(tabbed, 0, metrics.tmHeight) >= 0) {
            checks |= APP_GUI_LISTBOX_TABS_PAST;
        }
    }

    /* A box without the style keeps no stops. */
    if (SendMessageA(plain, LB_SETTABSTOPS, 1, (long) &stop) == 0) {
        checks |= APP_GUI_LISTBOX_TABS_PLAIN;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
