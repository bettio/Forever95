/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Hands the window system what a careless program would: a MSG it may not
 * write, DCs that were given back or never were, and windows that are gone.
 * Each is refused without harm, and a message the refused GetMessageA could
 * not deliver is still there afterwards. One bit per rule that held, with the
 * app_checks signature (ADR-029).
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

typedef struct
{
    void *hdc;
    int fErase;
    RECT rcPaint;
    int fRestore;
    int fIncUpdate;
    unsigned char rgbReserved[32];
} PAINTSTRUCT;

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
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) int __stdcall UpdateWindow(void *hWnd);
__declspec(dllimport) int __stdcall GetMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                unsigned int wMsgFilterMax);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) void *__stdcall BeginPaint(void *hWnd, PAINTSTRUCT *lpPaint);
__declspec(dllimport) int __stdcall EndPaint(void *hWnd, const PAINTSTRUCT *lpPaint);
__declspec(dllimport) int __stdcall GetClientRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) int __stdcall InvalidateRect(void *hWnd, const RECT *lpRect, int bErase);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall TextOutA(void *hdc, int nXStart, int nYStart,
                                            const char *lpString, int cchString);

#define WM_PAINT 0x000FU
#define WM_MARK 0x0501U
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define SW_SHOW 5
#define COLOR_WINDOW 5

/* An address below 4 MiB: mapped, but only for the kernel. */
#define KERNEL_ONLY ((void *) 0x1000)

static int paints;
static void *painted_dc;
static int painted_text;
static int painted_rect;
static void *old_dc;

static long __stdcall window_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    if (message == WM_PAINT) {
        PAINTSTRUCT paint;
        void *dc = BeginPaint(hwnd, &paint);

        paints++;
        painted_dc = dc;
        painted_text = TextOutA(dc, 10, 10, "edges", 5);
        painted_rect = paint.rcPaint.left == 0 && paint.rcPaint.top == 0 &&
                       paint.rcPaint.right == 312 && paint.rcPaint.bottom == 213 &&
                       paint.hdc == dc && paint.fErase == 0;
        EndPaint(hwnd, &paint);
        old_dc = dc;
        return 0;
    }
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static unsigned long check_bad_msg(void)
{
    MSG message;

    PostMessageA(0, WM_MARK, 7, 0);
    if (GetMessageA((MSG *) KERNEL_ONLY, 0, 0, 0) == -1 &&
        GetMessageA(&message, 0, 0, 0) == 1 && message.message == WM_MARK &&
        message.wParam == 7) {
        return APP_GUI_EDGE_BAD_MSG;
    }
    return 0;
}

static unsigned long check_paint(void *window)
{
    unsigned long bits = 0;

    ShowWindow(window, SW_SHOW);
    UpdateWindow(window);
    if (painted_dc != 0 && painted_text && painted_rect) {
        bits |= APP_GUI_EDGE_PAINTED;
    }
    if (!TextOutA(old_dc, 0, 0, "x", 1) && !TextOutA((void *) 0x401, 0, 0, "x", 1) &&
        !TextOutA(window, 0, 0, "x", 1)) {
        bits |= APP_GUI_EDGE_STALE_DC;
    }
    return bits;
}

/* Nothing of the client is invalid when all that was invalidated lies outside it. */
static unsigned long check_outside(void *window)
{
    RECT outside;
    int before = paints;

    outside.left = 400;
    outside.top = 400;
    outside.right = 500;
    outside.bottom = 500;
    if (InvalidateRect(window, &outside, 0) && UpdateWindow(window) && paints == before) {
        return APP_GUI_EDGE_OUTSIDE;
    }
    return 0;
}

static unsigned long check_refusals(void *window, void *gone)
{
    PAINTSTRUCT paint;
    RECT rect;

    if (BeginPaint(gone, &paint) == 0 && BeginPaint(window, (PAINTSTRUCT *) KERNEL_ONLY) == 0 &&
        GetClientRect(window, (RECT *) KERNEL_ONLY) == 0 && !InvalidateRect(gone, 0, 0) &&
        GetClientRect(gone, &rect) == 0 && GetClientRect(window, &rect) != 0 &&
        rect.right == 312 && rect.bottom == 213) {
        return APP_GUI_EDGE_REFUSED;
    }
    return 0;
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class;
    unsigned long bits = 0;
    void *window;
    void *gone;

    window_class.style = 0;
    window_class.lpfnWndProc = (void *) window_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hIcon = 0;
    window_class.hCursor = 0;
    window_class.hbrBackground = (void *) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = 0;
    window_class.lpszClassName = "F95_EDGES";

    RegisterClassA(&window_class);
    window = CreateWindowExA(0, "F95_EDGES", "edges", WS_OVERLAPPEDWINDOW, 40, 40, 320, 240, 0, 0,
                             GetModuleHandleA(0), 0);
    gone = CreateWindowExA(0, "F95_EDGES", "gone", WS_OVERLAPPEDWINDOW, 0, 0, 100, 100, 0, 0,
                           GetModuleHandleA(0), 0);
    DestroyWindow(gone);

    if (window != 0) {
        bits |= check_bad_msg();
        bits |= check_paint(window);
        bits |= check_outside(window);
        bits |= check_refusals(window, gone);
        DestroyWindow(window);
    }

    ExitProcess(APP_CHECKS_STATUS(bits));
}
