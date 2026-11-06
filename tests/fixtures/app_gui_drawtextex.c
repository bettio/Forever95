/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * DrawTextExA as COMCTL32 and Q43USER call it: Q43USER's own two calls, with
 * the answers Windows 95 gave them in a window's DC and its System font;
 * the same text without the parameters, as DrawTextA lays it out; and
 * parameters it cannot read refused. It reports what it found in its exit
 * status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    long left;
    long top;
    long right;
    long bottom;
} RECT;

typedef struct
{
    unsigned int cbSize;
    int iTabLength;
    int iLeftMargin;
    int iRightMargin;
    unsigned int uiLengthDrawn;
} DRAWTEXTPARAMS;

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

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);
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
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) int __stdcall DrawTextA(void *hDC, const char *lpString, int nCount,
                                              RECT *lpRect, unsigned int uFormat);
__declspec(dllimport) int __stdcall DrawTextExA(void *hdc, char *lpchText, int cchText,
                                                RECT *lprc, unsigned int dwDTFormat,
                                                DRAWTEXTPARAMS *lpDTParams);

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define COLOR_WINDOW 5
#define DT_WORDBREAK 0x0010U
#define DT_EXPANDTABS 0x0040U
#define DT_TABSTOP 0x0080U
#define DT_CALCRECT 0x0400U
#define ERROR_NOACCESS 998UL

static char text[] = "Tab\there and some more words";
static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static long __stdcall window_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static void place(RECT *rect)
{
    rect->left = 10;
    rect->top = 10;
    rect->right = 110;
    rect->bottom = 200;
}

/* Q43USER drawtextex: a tab length of 4, margins of 3 and 5. */
static unsigned long check_measured(void *dc)
{
    DRAWTEXTPARAMS params;
    RECT rect;
    unsigned long checks = 0;
    int height;

    app_fill(&params, 0, sizeof(params));
    params.cbSize = sizeof(params);
    params.iTabLength = 4;
    params.iLeftMargin = 3;
    params.iRightMargin = 5;
    place(&rect);
    CALL(height = DrawTextExA(dc, text, -1, &rect,
                              DT_EXPANDTABS | DT_TABSTOP | DT_WORDBREAK | DT_CALCRECT, &params));
    if (height == 48 && rect.left == 10 && rect.top == 10 && rect.right == 107 &&
        rect.bottom == 58 && params.uiLengthDrawn == 28 && params.iTabLength == 4 &&
        params.iLeftMargin == 3 && params.iRightMargin == 5) {
        checks |= APP_GUI_DRAWTEXTEX_CALC;
    }

    params.uiLengthDrawn = 0;
    place(&rect);
    CALL(height = DrawTextExA(dc, text, -1, &rect, DT_EXPANDTABS | DT_TABSTOP | DT_WORDBREAK,
                              &params));
    if (height == 48 && params.uiLengthDrawn == 28 && rect.right == 110) {
        checks |= APP_GUI_DRAWTEXTEX_DRAW;
    }

    return checks;
}

/* No parameters: no margins, and DrawTextA's lines. */
static unsigned long check_plain(void *dc)
{
    RECT ex;
    RECT plain;
    int ex_height;
    int plain_height;

    place(&ex);
    place(&plain);
    CALL(ex_height = DrawTextExA(dc, text, -1, &ex, DT_EXPANDTABS | DT_WORDBREAK | DT_CALCRECT,
                                 0));
    plain_height = DrawTextA(dc, text, -1, &plain, DT_EXPANDTABS | DT_WORDBREAK | DT_CALCRECT);
    if (ex_height == plain_height && ex.left == plain.left && ex.right == plain.right &&
        ex.bottom == plain.bottom) {
        return APP_GUI_DRAWTEXTEX_PLAIN;
    }

    return 0;
}

static unsigned long check_unreadable(void *dc)
{
    RECT rect;
    int height;

    place(&rect);
    SetLastError(0);
    CALL(height = DrawTextExA(dc, text, -1, &rect, DT_CALCRECT, (DRAWTEXTPARAMS *) 16));
    if (height == 0 && GetLastError() == ERROR_NOACCESS && rect.right == 110) {
        return APP_GUI_DRAWTEXTEX_UNREADABLE;
    }

    return 0;
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class;
    unsigned long checks = 0;
    void *window;
    void *dc;

    window_class.style = 0;
    window_class.lpfnWndProc = (void *) window_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hIcon = 0;
    window_class.hCursor = 0;
    window_class.hbrBackground = (void *) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = 0;
    window_class.lpszClassName = "F95_DRAWTEXTEX";
    RegisterClassA(&window_class);
    window = CreateWindowExA(0, "F95_DRAWTEXTEX", "text", WS_OVERLAPPEDWINDOW, 20, 20, 400, 300, 0,
                             0, GetModuleHandleA(0), 0);
    dc = window != 0 ? GetDC(window) : 0;
    if (dc == 0) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }

    checks |= check_measured(dc);
    checks |= check_plain(dc);
    checks |= check_unreadable(dc);
    if (stack_balanced) {
        checks |= APP_GUI_DRAWTEXTEX_STACK_BALANCE;
    }

    ReleaseDC(window, dc);
    DestroyWindow(window);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
