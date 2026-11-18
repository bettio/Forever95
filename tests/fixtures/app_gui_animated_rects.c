/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * DrawAnimatedRects as Q80SHL called it (dar, 80:492-496): from a small
 * rectangle to its window's, 0, IDANI_OPEN and IDANI_CLOSE answer TRUE at
 * once, IDANI_CAPTION answers TRUE after animating for a quarter to three
 * quarters of a second, and anything else answers FALSE; none touches the
 * last error. It reports what it found in its exit status (ADR-029).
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

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);
__declspec(dllimport) unsigned long __stdcall GetTickCount(void);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall DrawAnimatedRects(void *hwnd, int idAni, const RECT *lprcFrom,
                                                     const RECT *lprcTo);

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_VISIBLE 0x10000000UL
#define COLOR_WINDOW 5
#define SENTINEL 0x5A5AUL
#define AT_ONCE_MS 100UL
#define ANIMATED_MIN_MS 250UL
#define ANIMATED_MAX_MS 750UL

static void *window;
static RECT from = {20, 20, 60, 40};
static RECT to;
static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static long __stdcall plain_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                 long lparam)
{
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

/* Whether @p how answers @p want within the time given, the last error untouched. */
static int animates(int how, int want, unsigned long least, unsigned long most)
{
    unsigned long start;
    unsigned long elapsed;
    int answer;

    SetLastError(SENTINEL);
    start = GetTickCount();
    CALL(answer = DrawAnimatedRects(window, how, &from, &to));
    elapsed = GetTickCount() - start;
    return (answer != 0) == (want != 0) && elapsed >= least && elapsed < most &&
           GetLastError() == SENTINEL;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    WNDCLASSA window_class;

    window_class.style = 0;
    window_class.lpfnWndProc = plain_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hIcon = 0;
    window_class.hCursor = 0;
    window_class.hbrBackground = (void *) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = 0;
    window_class.lpszClassName = "F95_ANIMATED";
    RegisterClassA(&window_class);
    window = CreateWindowExA(0, "F95_ANIMATED", "Q80 animated", WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                             300, 200, 240, 160, 0, 0, GetModuleHandleA(0), 0);
    GetWindowRect(window, &to);

    if (animates(0, 1, 0, AT_ONCE_MS) && animates(1, 1, 0, AT_ONCE_MS) &&
        animates(2, 1, 0, AT_ONCE_MS)) {
        checks |= APP_ANIMATED_AT_ONCE;
    }
    if (animates(3, 1, ANIMATED_MIN_MS, ANIMATED_MAX_MS)) {
        checks |= APP_ANIMATED_CAPTION;
    }
    if (animates(4, 0, 0, AT_ONCE_MS) && animates(-1, 0, 0, AT_ONCE_MS)) {
        checks |= APP_ANIMATED_REFUSED;
    }

    DestroyWindow(window);
    if (stack_balanced) {
        checks |= APP_ANIMATED_STACK_BALANCE;
    }
    ExitProcess(APP_CHECKS_STATUS(checks));
}
