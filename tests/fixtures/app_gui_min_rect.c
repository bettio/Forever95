/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * HSHELL_GETMINRECT as run 9's Q83TRAY and Q84HOOK measured it on Windows
 * 95: with minimized windows hidden, a window minimized or restored sends
 * the registered "SHELLHOOK" message, code 5, to the task list, here a
 * window of another thread. Its lParam points above 0x80000000 at {WORD
 * hwnd, WORD 0, a 16-bit RECT}, 0 until the task list writes its button
 * there. With a button written, the window zooms to it and from it, which
 * takes a third of a second each way.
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

/* What HSHELL_GETMINRECT's lParam points at. */
typedef struct
{
    unsigned short hwnd;
    unsigned short zero;
    short left;
    short top;
    short right;
    short bottom;
} MINRECT;

__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                  unsigned long dwStackSize,
                                                  unsigned long(__stdcall *lpStartAddress)(void *),
                                                  void *lpParameter, unsigned long dwCreationFlags,
                                                  unsigned long *lpThreadId);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                 unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) unsigned long __stdcall GetTickCount(void);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) int __stdcall SystemParametersInfoA(unsigned int uiAction, unsigned int uiParam,
                                                          void *pvParam, unsigned int fWinIni);
__declspec(dllimport) unsigned int __stdcall RegisterWindowMessageA(const char *lpString);
__declspec(dllimport) int __stdcall InSendMessage(void);
__declspec(dllimport) int __stdcall GetMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                unsigned int wMsgFilterMax);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax, unsigned int wRemoveMsg);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                  long lParam);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) void __stdcall PostQuitMessage(int nExitCode);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                    unsigned int wParam, long lParam);
__declspec(dllimport) long __stdcall RegisterShellHook(void *hwnd, unsigned long fn);

#define WS_POPUP 0x80000000UL
#define WS_VISIBLE 0x10000000UL
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_EX_TOOLWINDOW 0x00000080UL
#define WM_CLOSE 0x0010U
#define WM_SYSCOMMAND 0x0112U
#define SC_MINIMIZE 0xF020U
#define SW_MINIMIZE 6
#define SW_RESTORE 9
#define PM_REMOVE 0x0001U
#define SPI_SETMINIMIZEDMETRICS 0x002CU
#define ARW_HIDE 8
#define HSHELL_GETMINRECT 5U
/* A zoom is eleven frames, three ticks apart; less than 300 ms is none. */
#define ZOOM_MILLISECONDS 300UL

static unsigned int shellhook;
static void *volatile tray;
/* What the task list saw of the last GETMINRECT, and whether it writes a button. */
static volatile int answers_button;
static volatile int heard;
static volatile int heard_sent;
static volatile unsigned short heard_hwnd;
static volatile int heard_high;
static volatile int heard_fresh;

static long __stdcall tray_procedure(void *hwnd, unsigned int message, unsigned int wparam,
                                     long lparam)
{
    if (message == shellhook && shellhook != 0 && wparam == HSHELL_GETMINRECT) {
        MINRECT *block = (MINRECT *) lparam;

        heard++;
        heard_sent = InSendMessage();
        heard_high = (unsigned long) lparam >= 0x80000000UL;
        if (heard_high) {
            heard_hwnd = block->hwnd;
            heard_fresh = block->zero == 0 && block->left == 0 && block->top == 0 &&
                          block->right == 0 && block->bottom == 0;
            if (answers_button) {
                block->left = 223;
                block->top = 456;
                block->right = 383;
                block->bottom = 478;
            }
        }
        return 0;
    }
    if (message == WM_CLOSE) {
        DestroyWindow(hwnd);
        PostQuitMessage(0);
        return 0;
    }

    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static unsigned long __stdcall tray_thread(void *parameter)
{
    MSG message;

    (void) parameter;
    tray = CreateWindowExA(WS_EX_TOOLWINDOW, "F95_MIN_RECT", "tray", WS_POPUP, 0, 452, 640, 28, 0,
                           0, GetModuleHandleA(0), 0);
    while (GetMessageA(&message, 0, 0, 0) > 0) {
        DispatchMessageA(&message);
    }

    return 0;
}

static long __stdcall procedure(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static void pump(void)
{
    MSG message;

    while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
        DispatchMessageA(&message);
    }
}

static int arrange(int how)
{
    MINIMIZEDMETRICS metrics;

    app_fill(&metrics, 0, sizeof(metrics));
    metrics.cbSize = sizeof(metrics);
    metrics.iWidth = 154;
    metrics.iArrange = how;

    return SystemParametersInfoA(SPI_SETMINIMIZEDMETRICS, sizeof(metrics), &metrics, 0);
}

/* Whether the last GETMINRECT came as a send, fresh, naming @p window. */
static int heard_about(void *window)
{
    return heard_sent && heard_high && heard_fresh &&
           heard_hwnd == (unsigned short) (unsigned long) window;
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class;
    unsigned long checks = 0;
    unsigned long thread_id;

    app_fill(&window_class, 0, sizeof(window_class));
    window_class.lpfnWndProc = (void *) tray_procedure;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.lpszClassName = "F95_MIN_RECT";
    RegisterClassA(&window_class);
    window_class.lpfnWndProc = (void *) procedure;
    window_class.lpszClassName = "F95_MIN_RECT_W";
    RegisterClassA(&window_class);
    shellhook = RegisterWindowMessageA("SHELLHOOK");

    void *thread = CreateThread(0, 0, tray_thread, 0, 0, &thread_id);

    for (int wait = 0; wait < 200 && tray == 0; wait++) {
        Sleep(10);
    }
    RegisterShellHook(tray, 3);
    arrange(ARW_HIDE);

    void *window = CreateWindowExA(0, "F95_MIN_RECT_W", "w", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 40,
                                   40, 200, 120, 0, 0, GetModuleHandleA(0), 0);

    pump();

    /* The task list writes its button: the minimize sends, then zooms (Q83TRAY 496-497). */
    answers_button = 1;

    unsigned long start = GetTickCount();

    ShowWindow(window, SW_MINIMIZE);

    unsigned long minimizing = GetTickCount() - start;
    int minimize_heard = heard == 1 && heard_about(window);

    pump();
    start = GetTickCount();
    ShowWindow(window, SW_RESTORE);

    unsigned long restoring = GetTickCount() - start;

    pump();
    if (minimize_heard) {
        checks |= APP_MIN_RECT_SENT;
    }
    if (heard == 2 && heard_about(window)) {
        checks |= APP_MIN_RECT_RESTORE;
    }
    if (minimizing >= ZOOM_MILLISECONDS && restoring >= ZOOM_MILLISECONDS) {
        checks |= APP_MIN_RECT_ZOOM;
    }

    /* Unanswered, the block stays 0 (Q84HOOK 88-89), and SC_MINIMIZE sends it too. */
    answers_button = 0;
    SendMessageA(window, WM_SYSCOMMAND, SC_MINIMIZE, 0);
    pump();
    if (heard == 3 && heard_about(window)) {
        checks |= APP_MIN_RECT_SYSCOMMAND;
    }

    arrange(0);
    RegisterShellHook(tray, 0);
    DestroyWindow(window);
    PostMessageA(tray, WM_CLOSE, 0, 0);
    WaitForSingleObject(thread, 5000);
    CloseHandle(thread);
    pump();
    ExitProcess(APP_CHECKS_STATUS(checks));
}
