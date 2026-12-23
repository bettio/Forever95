/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The cursor-gone program: a cursor of its own, a black square whose hot spot
 * is well inside it, shown over a green window that covers the screen and
 * destroyed while it is shown. Once the pointer has moved on, the screen
 * where the square was is green again everywhere. So it is once a caret has
 * moved away from under the pointer, and then the pointer itself. It reports
 * what it found in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    unsigned int style;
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
    int fIcon;
    unsigned long xHotspot;
    unsigned long yHotspot;
    void *hbmMask;
    void *hbmColor;
} ICONINFO;

__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                      const char *lpClassName,
                                                      const char *lpWindowName,
                                                      unsigned long dwStyle, int X, int Y,
                                                      int nWidth, int nHeight, void *hWndParent,
                                                      void *hMenu, void *hInstance,
                                                      void *lpParam);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                    unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax, unsigned int wRemoveMsg);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) void __stdcall mouse_event(unsigned long dwFlags, unsigned long dx,
                                                 unsigned long dy, unsigned long dwData,
                                                 unsigned long dwExtraInfo);
__declspec(dllimport) void *__stdcall SetCursor(void *hCursor);
__declspec(dllimport) void *__stdcall CreateIconIndirect(ICONINFO *piconinfo);
__declspec(dllimport) int __stdcall DestroyCursor(void *hCursor);
__declspec(dllimport) int __stdcall CreateCaret(void *hWnd, void *hBitmap, int nWidth,
                                                int nHeight);
__declspec(dllimport) int __stdcall SetCaretPos(int X, int Y);
__declspec(dllimport) int __stdcall ShowCaret(void *hWnd);
__declspec(dllimport) int __stdcall DestroyCaret(void);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) void *__stdcall CreateSolidBrush(unsigned long color);
__declspec(dllimport) void *__stdcall CreateBitmap(int nWidth, int nHeight, unsigned int nPlanes,
                                                   unsigned int nBitCount, const void *lpBits);
__declspec(dllimport) int __stdcall DeleteObject(void *ho);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int x, int y);

#define WS_POPUP 0x80000000UL
#define WS_VISIBLE 0x10000000UL
#define PM_REMOVE 1U
#define MOUSEEVENTF_MOVE 0x0001UL
#define MOUSEEVENTF_ABSOLUTE 0x8000UL
#define GREEN 0x00008000UL

/* The pointer first, the hot spot inside the square, and the box looked at around it. */
#define AT_X 320L
#define AT_Y 240L
#define HOT 20UL
#define SIDE 32L
#define MARGIN 4L

static long __stdcall window_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static void pump(void)
{
    MSG msg;

    for (int round = 0; round < 10; round++) {
        while (PeekMessageA(&msg, 0, 0, 0, PM_REMOVE)) {
            DispatchMessageA(&msg);
        }
        Sleep(10);
    }
}

static unsigned long absolute(long pixel, long extent)
{
    return ((unsigned long) pixel * 65536UL + 32768UL) / (unsigned long) extent;
}

static void place(long x, long y)
{
    mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE, absolute(x, 640), absolute(y, 480), 0, 0);
}

/* A black square, opaque everywhere: its mask and its picture all zero bits. */
static void *black_cursor(void)
{
    static unsigned char bits[SIDE * 2 * SIDE / 8];
    ICONINFO info = {0, HOT, HOT, 0, 0};
    void *cursor;

    info.hbmMask = CreateBitmap(SIDE, 2 * SIDE, 1, 1, bits);
    cursor = CreateIconIndirect(&info);
    DeleteObject(info.hbmMask);

    return cursor;
}

/* Every pixel of the square's box, and a band around it, is the window's green. */
static int green_where_it_was(void)
{
    void *dc = GetDC(0);
    long left = AT_X - (long) HOT - MARGIN;
    long top = AT_Y - (long) HOT - MARGIN;
    int green = 1;

    for (long y = top; y < top + SIDE + 2 * MARGIN && green; y++) {
        for (long x = left; x < left + SIDE + 2 * MARGIN && green; x++) {
            if (GetPixel(dc, x, y) != GREEN) {
                green = 0;
            }
        }
    }
    ReleaseDC(0, dc);

    return green;
}

static int caret_gone_from_under(void *window)
{
    int seen;

    CreateCaret(window, 0, 4, 12);
    SetCaretPos(AT_X + 2, AT_Y + 2);
    ShowCaret(window);
    seen = !green_where_it_was();
    place(AT_X, AT_Y);
    pump();
    SetCaretPos(10, 10);
    place(100, 100);
    pump();

    int clean = green_where_it_was();

    DestroyCaret();

    return seen && clean;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    WNDCLASSA window_class = {0};
    void *window;
    void *cursor;

    window_class.lpfnWndProc = (void *) window_proc;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hbrBackground = CreateSolidBrush(GREEN);
    window_class.lpszClassName = "CursorGone";
    RegisterClassA(&window_class);
    window = CreateWindowExA(0, "CursorGone", "", WS_POPUP | WS_VISIBLE, 0, 0, 640, 480, 0, 0,
                             window_class.hInstance, 0);
    pump();
    place(AT_X, AT_Y);
    pump();

    cursor = black_cursor();
    SetCursor(cursor);
    pump();
    if (window != 0 && cursor != 0 && DestroyCursor(cursor)) {
        checks |= APP_CURSORGONE_MADE;
    }
    place(100, 100);
    pump();
    if (green_where_it_was()) {
        checks |= APP_CURSORGONE_CLEAN;
    }
    if (caret_gone_from_under(window)) {
        checks |= APP_CURSORGONE_CARET;
    }

    DestroyWindow(window);
    DeleteObject(window_class.hbrBackground);
    SetLastError(0);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
