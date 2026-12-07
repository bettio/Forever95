/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A property sheet's change of page as MFC 3.0's own sheet makes it, which
 * WordPad's Options box is: the page shown hidden, the next made hidden at a
 * place of its own with its control, shown and drawn there, then moved to
 * where the first page was, all before the sheet, which does not clip its
 * children, has painted what the first page's going left it owing. The new
 * page and its control show after, not the sheet's face. It reports what it
 * found in its exit status (ADR-029).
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
    void *hwnd;
    unsigned int message;
    unsigned int wParam;
    long lParam;
    unsigned long time;
    long x;
    long y;
} MSG;

typedef struct
{
    long left;
    long top;
    long right;
    long bottom;
} RECT;

__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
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
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) int __stdcall UpdateWindow(void *hWnd);
__declspec(dllimport) int __stdcall SetWindowPos(void *hWnd, void *hWndInsertAfter, int X, int Y,
                                                 int cx, int cy, unsigned int uFlags);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax, unsigned int wRemoveMsg);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int nXPos, int nYPos);
__declspec(dllimport) void *__stdcall CreateSolidBrush(unsigned long crColor);

#define WS_POPUP 0x80000000UL
#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define SW_HIDE 0
#define SW_SHOW 5
#define SWP_NOSIZE 0x0001U
#define SWP_NOZORDER 0x0004U
#define PM_REMOVE 0x0001U
#define GREY 0x00C0C0C0UL
#define GREEN 0x0000FF00UL
#define RED 0x000000FFUL
/* How many times the control is read, 10 ms apart, before giving up: 2 s. */
#define LOOKS 200

static void pump(void)
{
    MSG message;

    while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
        DispatchMessageA(&message);
    }
}

/* Whether the screen shows @p colour at the middle of @p window within two seconds. */
static int shows(void *window, unsigned long colour)
{
    RECT place;

    if (!GetWindowRect(window, &place)) {
        return 0;
    }
    for (int look = 0; look < LOOKS; look++) {
        void *screen;
        unsigned long pixel;

        pump();
        screen = GetDC(0);
        pixel = GetPixel(screen, (int) (place.left + place.right) / 2,
                         (int) (place.top + place.bottom) / 2);
        ReleaseDC(0, screen);
        if (pixel == colour) {
            return 1;
        }
        Sleep(10);
    }

    return 0;
}

static void register_class(const char *name, unsigned long colour)
{
    WNDCLASSA window_class;

    app_fill(&window_class, 0, sizeof(window_class));
    window_class.lpfnWndProc = (void *) DefWindowProcA;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hbrBackground = CreateSolidBrush(colour);
    window_class.lpszClassName = name;
    RegisterClassA(&window_class);
}

/* A page and its control, made hidden at @p x, @p y of the sheet. */
static void *page_at(void *sheet, int x, int y, void **control_out)
{
    void *page = CreateWindowExA(0, "F95_PAGE", "", WS_CHILD, x, y, 200, 100, sheet, 0,
                                 GetModuleHandleA(0), 0);

    *control_out = CreateWindowExA(0, "F95_CONTROL", "", WS_CHILD | WS_VISIBLE, 10, 10, 40, 20,
                                   page, 0, GetModuleHandleA(0), 0);

    return page;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    void *sheet;
    void *first;
    void *first_control;
    void *next;
    void *next_control;

    register_class("F95_SHEET", GREY);
    register_class("F95_PAGE", GREEN);
    register_class("F95_CONTROL", RED);
    sheet = CreateWindowExA(0, "F95_SHEET", "", WS_POPUP | WS_VISIBLE, 100, 100, 300, 200, 0, 0,
                            GetModuleHandleA(0), 0);
    first = page_at(sheet, 20, 30, &first_control);
    ShowWindow(first, SW_SHOW);
    if (sheet == 0 || first == 0 || first_control == 0 || !shows(first_control, RED)) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }

    /* The change of page, with no message handled in between, as MFC makes it. */
    ShowWindow(first, SW_HIDE);
    next = page_at(sheet, 40, 60, &next_control);
    ShowWindow(next, SW_SHOW);
    UpdateWindow(next);
    SetWindowPos(next, 0, 20, 30, 0, 0, SWP_NOSIZE | SWP_NOZORDER);

    if (shows(next_control, RED)) {
        checks |= APP_GUI_PAGES_CONTROL;
    }
    /* The page's own face, at its middle, beside its control. */
    if (shows(next, GREEN)) {
        checks |= APP_GUI_PAGES_FACE;
    }

    DestroyWindow(sheet);
    pump();
    ExitProcess(APP_CHECKS_STATUS(checks));
}
