/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * What a program asks the window system about its own windows, and the calls
 * no probe of Windows 95 exercised: the capture taken, passed on and let go,
 * each holder told; points mapped both ways; a message looked at and left,
 * then taken; the update rectangle; a class read back; a procedure called
 * through CallWindowProcA; a child's id, the active window and the desktop.
 * One bit per rule that held, with the app_checks signature (ADR-029).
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
    long x;
    long y;
} POINT;

typedef struct
{
    void *hdc;
    int fErase;
    RECT rcPaint;
    int fRestore;
    int fIncUpdate;
    unsigned char rgbReserved[32];
} PAINTSTRUCT;

typedef long(__stdcall *WNDPROC)(void *, unsigned int, unsigned int, long);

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
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax, unsigned int wRemoveMsg);
__declspec(dllimport) void *__stdcall BeginPaint(void *hWnd, PAINTSTRUCT *lpPaint);
__declspec(dllimport) int __stdcall EndPaint(void *hWnd, const PAINTSTRUCT *lpPaint);
__declspec(dllimport) int __stdcall InvalidateRect(void *hWnd, const RECT *lpRect, int bErase);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) void *__stdcall GetActiveWindow(void);
__declspec(dllimport) void *__stdcall GetCapture(void);
__declspec(dllimport) void *__stdcall SetCapture(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseCapture(void);
__declspec(dllimport) int __stdcall GetDlgCtrlID(void *hWnd);
__declspec(dllimport) void *__stdcall GetDesktopWindow(void);
__declspec(dllimport) int __stdcall GetUpdateRect(void *hWnd, RECT *lpRect, int bErase);
__declspec(dllimport) int __stdcall ClientToScreen(void *hWnd, POINT *lpPoint);
__declspec(dllimport) int __stdcall ScreenToClient(void *hWnd, POINT *lpPoint);
__declspec(dllimport) int __stdcall GetClassInfoA(void *hInstance, const char *lpClassName,
                                                  WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) int __stdcall GetSystemMetrics(int nIndex);
__declspec(dllimport) unsigned long __stdcall GetSysColor(int nIndex);
__declspec(dllimport) void *__stdcall GetSysColorBrush(int nIndex);
__declspec(dllimport) int __stdcall AdjustWindowRect(RECT *lpRect, unsigned long dwStyle, int bMenu);
__declspec(dllimport) unsigned long __stdcall SetBkColor(void *hdc, unsigned long crColor);
__declspec(dllimport) unsigned long __stdcall GetBkColor(void *hdc);
__declspec(dllimport) int __stdcall GetDeviceCaps(void *hdc, int nIndex);
__declspec(dllimport) int __stdcall GetTextExtentPointA(void *hdc, const char *lpString, int c,
                                                        POINT *lpSize);
__declspec(dllimport) void *__stdcall SelectObject(void *hdc, void *hgdiobj);
__declspec(dllimport) int __stdcall DeleteObject(void *hObject);
__declspec(dllimport) void *__stdcall GetStockObject(int fnObject);
__declspec(dllimport) int __stdcall TextOutA(void *hdc, int nXStart, int nYStart,
                                            const char *lpString, int cchString);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int nXPos, int nYPos);
__declspec(dllimport) long __stdcall CallWindowProcA(WNDPROC lpPrevWndFunc, void *hWnd,
                                                     unsigned int Msg, unsigned int wParam,
                                                     long lParam);

#define WM_CAPTURECHANGED 0x0215U
#define WM_USER 0x0400U
#define WM_MARK (WM_USER + 1)
#define WM_CALLED (WM_USER + 2)
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define SW_SHOW 5
#define COLOR_WINDOW 5
#define PM_NOREMOVE 0
#define PM_REMOVE 1
#define CHILD_ID 55
#define CALLED_ANSWER 0x1234L
#define DESKTOP_WINDOW ((void *) 0x80)
#define SM_CXSCREEN 0
#define SM_CYCAPTION 4
#define COLOR_BTNFACE 15
#define DRIVERVERSION 0
#define HORZSIZE 4
#define VERTSIZE 6
#define BITSPIXEL 12
#define LOGPIXELSY 90
#define WHITE_BRUSH 0
#define SYSTEM_FONT 13
#define RED 0x000000FFUL
#define WHITE 0x00FFFFFFUL
#define LTGRAY 0x00C0C0C0UL

/* What the windows were told of the capture: who heard, and whom it names. */
static void *capture_told[4];
static long capture_named[4];
static int capture_heard;

/* What CallWindowProcA handed the procedure. */
static void *called_window;
static unsigned int called_wparam;
static long called_lparam;

static long __stdcall window_proc(void *window, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    if (message == WM_CAPTURECHANGED && capture_heard < 4) {
        capture_told[capture_heard] = window;
        capture_named[capture_heard] = lparam;
        capture_heard++;
        return 0;
    }
    if (message == WM_CALLED) {
        called_window = window;
        called_wparam = wparam;
        called_lparam = lparam;
        return CALLED_ANSWER;
    }

    return DefWindowProcA(window, message, wparam, lparam);
}

static unsigned long check_capture(void *window, void *child)
{
    void *first = SetCapture(window);
    void *held = GetCapture();
    void *passed = SetCapture(child);
    int told_once = capture_heard == 1 && capture_told[0] == window &&
                    capture_named[0] == (long) child;
    int released = ReleaseCapture();

    if (first == 0 && held == window && passed == window && told_once && released &&
        capture_heard == 2 && capture_told[1] == child && capture_named[1] == 0 &&
        GetCapture() == 0 && ReleaseCapture() && capture_heard == 2 &&
        SetCapture((void *) 0x1234) == 0 && GetCapture() == 0) {
        return APP_GUI_QUERY_CAPTURE;
    }
    return 0;
}

/* A window at 40,40 has its client at 44,63; its child's is where it was put in it. */
static unsigned long check_map(void *window, void *child)
{
    POINT point = {0, 0};
    POINT child_point = {0, 0};
    POINT back = {50, 70};
    int ok = ClientToScreen(window, &point) && point.x == 44 && point.y == 63;

    ok = ok && ClientToScreen(child, &child_point) && child_point.x == 54 && child_point.y == 73;
    ok = ok && ScreenToClient(window, &back) && back.x == 6 && back.y == 7;
    ok = ok && !ClientToScreen((void *) 0x1234, &point);

    return ok ? APP_GUI_QUERY_MAP : 0;
}

static unsigned long check_peek(void *window)
{
    MSG message;
    int ok = PostMessageA(window, WM_MARK, 7, 0);

    ok = ok && PeekMessageA(&message, 0, WM_MARK, WM_MARK, PM_NOREMOVE) &&
         message.message == WM_MARK && message.wParam == 7 && message.hwnd == window;
    ok = ok && PeekMessageA(&message, 0, WM_MARK, WM_MARK, PM_NOREMOVE) && message.wParam == 7;
    ok = ok && PeekMessageA(&message, 0, WM_MARK, WM_MARK, PM_REMOVE) && message.wParam == 7;
    ok = ok && !PeekMessageA(&message, 0, WM_MARK, WM_MARK, PM_REMOVE);

    return ok ? APP_GUI_QUERY_PEEK : 0;
}

static unsigned long check_update(void *window)
{
    PAINTSTRUCT paint;
    RECT area = {3, 4, 30, 40};
    RECT update = {1, 1, 1, 1};
    int ok;

    BeginPaint(window, &paint);
    EndPaint(window, &paint);
    ok = !GetUpdateRect(window, &update, 0) && update.left == 0 && update.top == 0 &&
         update.right == 0 && update.bottom == 0;
    InvalidateRect(window, &area, 0);
    ok = ok && GetUpdateRect(window, &update, 0) && update.left == 3 && update.top == 4 &&
         update.right == 30 && update.bottom == 40 && GetUpdateRect(window, 0, 0);
    BeginPaint(window, &paint);
    EndPaint(window, &paint);
    ok = ok && !GetUpdateRect(window, 0, 0);

    return ok ? APP_GUI_QUERY_UPDATE : 0;
}

static unsigned long check_class(void)
{
    WNDCLASSA own;
    WNDCLASSA button;
    int ok = GetClassInfoA(GetModuleHandleA(0), "F95_QUERIES", &own) &&
             own.lpfnWndProc == (void *) window_proc && own.cbWndExtra == 8 &&
             own.cbClsExtra == 4 && own.hbrBackground == (void *) (COLOR_WINDOW + 1) &&
             own.style == 3;

    ok = ok && GetClassInfoA(0, "BUTTON", &button) && button.cbWndExtra == 6 &&
         button.style == 0x8B && button.lpfnWndProc != 0;
    ok = ok && !GetClassInfoA(0, "F95_NO_SUCH_CLASS", &own);

    return ok ? APP_GUI_QUERY_CLASS : 0;
}

static unsigned long check_call(void *window)
{
    unsigned long before;
    unsigned long after;
    long answer;
    long none;

    __asm__ __volatile__("movl %%esp, %0" : "=r"(before));
    answer = CallWindowProcA(window_proc, window, WM_CALLED, 7, 9);
    none = CallWindowProcA(0, window, WM_CALLED, 1, 2);
    __asm__ __volatile__("movl %%esp, %0" : "=r"(after));

    if (answer == CALLED_ANSWER && called_window == window && called_wparam == 7 &&
        called_lparam == 9 && none == 0 && before == after) {
        return APP_GUI_QUERY_CALL;
    }
    return 0;
}

/* The screen, the system colours and a DC's background, down to a pixel. */
static unsigned long check_gdi(void *window)
{
    RECT rect = {0, 0, 320, 240};
    POINT extent = {0, 0};
    void *dc = GetDC(window);
    void *face = GetSysColorBrush(COLOR_BTNFACE);
    int ok = dc != 0 && face != 0;

    ok = ok && GetSystemMetrics(SM_CXSCREEN) == 640 && GetSystemMetrics(SM_CYCAPTION) == 19 &&
         GetSystemMetrics(-1) == 0 && GetSysColor(COLOR_BTNFACE) == LTGRAY;
    ok = ok && AdjustWindowRect(&rect, WS_OVERLAPPEDWINDOW, 0) && rect.left == -4 &&
         rect.top == -23 && rect.right == 324 && rect.bottom == 244;
    ok = ok && GetDeviceCaps(dc, BITSPIXEL) == 32 && GetDeviceCaps(dc, LOGPIXELSY) == 96;
    /* Q53GAME's: the screen's millimetres at 96 dots per inch, and the driver's version. */
    ok = ok && GetDeviceCaps(dc, HORZSIZE) == 169 && GetDeviceCaps(dc, VERTSIZE) == 127 &&
         GetDeviceCaps(dc, DRIVERVERSION) == 0x400;
    /* The System font: a and b are 8 pixels wide, c 7 (Q35FONT widths). */
    ok = ok && GetTextExtentPointA(dc, "abc", 3, &extent) && extent.x == 23 && extent.y == 16;
    ok = ok && SelectObject(dc, face) == GetStockObject(WHITE_BRUSH) && DeleteObject(face) &&
         SelectObject(dc, GetStockObject(WHITE_BRUSH)) == face;
    ok = ok && SelectObject(dc, GetStockObject(SYSTEM_FONT)) == GetStockObject(SYSTEM_FONT);
    ok = ok && SetBkColor(dc, RED) == WHITE && GetBkColor(dc) == RED && TextOutA(dc, 0, 0, " ", 1) &&
         GetPixel(dc, 0, 0) == RED;
    if (dc != 0) {
        ReleaseDC(window, dc);
    }

    return ok ? APP_GUI_QUERY_GDI : 0;
}

static unsigned long check_names(void *window, void *child)
{
    if (GetDlgCtrlID(child) == CHILD_ID && GetDlgCtrlID(window) == 0 &&
        GetActiveWindow() == window && GetDesktopWindow() == DESKTOP_WINDOW) {
        return APP_GUI_QUERY_NAMES;
    }
    return 0;
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class;
    unsigned long bits = 0;
    void *window;
    void *child;

    window_class.style = 3;
    window_class.lpfnWndProc = (void *) window_proc;
    window_class.cbClsExtra = 4;
    window_class.cbWndExtra = 8;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hIcon = 0;
    window_class.hCursor = 0;
    window_class.hbrBackground = (void *) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = 0;
    window_class.lpszClassName = "F95_QUERIES";

    RegisterClassA(&window_class);
    window = CreateWindowExA(0, "F95_QUERIES", "queries", WS_OVERLAPPEDWINDOW, 40, 40, 320, 240, 0,
                             0, GetModuleHandleA(0), 0);
    child = CreateWindowExA(0, "F95_QUERIES", "child", WS_CHILD | WS_VISIBLE, 10, 10, 50, 30,
                            window, (void *) CHILD_ID, GetModuleHandleA(0), 0);

    if (window != 0 && child != 0) {
        ShowWindow(window, SW_SHOW);
        bits |= check_names(window, child);
        bits |= check_capture(window, child);
        bits |= check_map(window, child);
        bits |= check_peek(window);
        bits |= check_update(window);
        bits |= check_class();
        bits |= check_call(window);
        bits |= check_gdi(window);
        DestroyWindow(window);
    }

    ExitProcess(APP_CHECKS_STATUS(bits));
}
