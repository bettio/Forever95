/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A console's new title reaches a shell as any window's new title does. The
 * program runs on a console it shows, listens as a taskbar does, and
 * retitles its console: the listener is posted HSHELL_REDRAW for the
 * console's window, as Q84HOOK measured at SetWindowTextA, so that a
 * taskbar's button can follow the title, and the window has the new title.
 * It reports through its exit status (ADR-029).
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
    unsigned int cbSize;
    int iWidth;
    int iHorzGap;
    int iVertGap;
    int iArrange;
} MINIMIZEDMETRICS;

__declspec(dllimport) int __stdcall SetConsoleTitleA(const char *lpConsoleTitle);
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
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                  const char *lpWindowName);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) int __stdcall GetWindowTextA(void *hWnd, char *lpString, int nMaxCount);
__declspec(dllimport) unsigned int __stdcall RegisterWindowMessageA(const char *lpString);
__declspec(dllimport) int __stdcall SystemParametersInfoA(unsigned int uiAction, unsigned int uiParam,
                                                          void *pvParam, unsigned int fWinIni);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax, unsigned int wRemoveMsg);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                    unsigned int wParam, long lParam);
__declspec(dllimport) long __stdcall RegisterShellHook(void *hwnd, unsigned long fn);

#define WS_POPUP 0x80000000UL
#define WS_EX_TOOLWINDOW 0x00000080UL
#define PM_REMOVE 0x0001U
#define SPI_SETMINIMIZEDMETRICS 0x002CU
#define ARW_HIDE 8
#define HSHELL_REDRAW 6U
/* RegisterShellHook's types: forgotten, and listening as a task manager does. */
#define SHELL_HOOK_FORGET 0UL
#define SHELL_HOOK_TASKMAN 3UL
/* The console's window is looked for this many times, this far apart. */
#define WINDOW_TRIES 100UL
#define WINDOW_STEP 50UL

void mainCRTStartup(void);

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static unsigned int shellhook;
static void *console;
static int redrawn;

static long __stdcall procedure(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    if (message == shellhook && shellhook != 0) {
        if (wparam == HSHELL_REDRAW && console != 0 && (void *) lparam == console) {
            redrawn = 1;
        }
        return 0;
    }

    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static void pump(void)
{
    MSG message;
    int got;

    for (;;) {
        CALL(got = PeekMessageA(&message, 0, 0, 0, PM_REMOVE));
        if (!got) {
            return;
        }
        CALL(DispatchMessageA(&message));
    }
}

/* The console's window once its view has made it and shows it, titled @p title. */
static void *console_window(const char *title)
{
    for (unsigned long tries = 0; tries < WINDOW_TRIES; tries++) {
        void *window;
        int visible = 0;

        CALL(window = FindWindowA("tty", title));
        if (window != 0) {
            CALL(visible = IsWindowVisible(window));
        }
        if (visible) {
            return window;
        }
        CALL(Sleep(WINDOW_STEP));
    }

    return 0;
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class;
    MINIMIZEDMETRICS metrics;
    char title[16];
    unsigned long checks = 0;
    void *listener;
    int retitled;

    app_fill(&window_class, 0, sizeof(window_class));
    window_class.lpfnWndProc = (void *) procedure;
    CALL(window_class.hInstance = GetModuleHandleA(0));
    window_class.lpszClassName = "F95_CONSOLE_REDRAW";
    CALL(RegisterClassA(&window_class));
    CALL(shellhook = RegisterWindowMessageA("SHELLHOOK"));
    CALL(listener = CreateWindowExA(WS_EX_TOOLWINDOW, "F95_CONSOLE_REDRAW", "tray", WS_POPUP, 0,
                                    452, 640, 28, 0, 0, window_class.hInstance, 0));

    /* The window is found by a title of the program's own, shown before anyone listens. */
    CALL(SetConsoleTitleA("before"));
    console = console_window("before");

    /* A taskbar listens with minimized windows hidden (Q83TRAY). */
    app_fill(&metrics, 0, sizeof(metrics));
    metrics.cbSize = sizeof(metrics);
    metrics.iWidth = 154;
    metrics.iArrange = ARW_HIDE;
    CALL(SystemParametersInfoA(SPI_SETMINIMIZEDMETRICS, sizeof(metrics), &metrics, 0));
    CALL(RegisterShellHook(listener, SHELL_HOOK_TASKMAN));
    pump();
    redrawn = 0;

    CALL(retitled = SetConsoleTitleA("after"));
    for (unsigned long tries = 0; tries < WINDOW_TRIES && !redrawn; tries++) {
        pump();
        if (!redrawn) {
            CALL(Sleep(WINDOW_STEP));
        }
    }
    if (retitled && console != 0 && redrawn) {
        checks |= APP_CONSOLE_REDRAW_TOLD;
    }

    app_fill(title, 0, sizeof(title));
    if (console != 0) {
        CALL(GetWindowTextA(console, title, sizeof(title)));
    }
    if (console != 0 && app_text_equal(title, "after")) {
        checks |= APP_CONSOLE_REDRAW_TITLE;
    }

    CALL(RegisterShellHook(listener, SHELL_HOOK_FORGET));
    CALL(DestroyWindow(listener));
    if (stack_balanced) {
        checks |= APP_CONSOLE_REDRAW_STACK_BALANCE;
    }
    ExitProcess(APP_CHECKS_STATUS(checks));
}
