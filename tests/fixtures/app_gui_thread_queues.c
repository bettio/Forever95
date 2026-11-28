/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A thread's message queue and windows end with the thread, its process going
 * on (ADR-226): seventy threads in turn each make a window, take a message
 * posted to it and end, past the sixty-four queues there are, where queues
 * kept until the process ended ran out at the sixteenth; a thread that ends
 * with its window shown and active takes the window away, the window under it
 * is repainted where it was, a taskbar's listener is told the window went, and
 * the window is no longer the active one. It reports what it found in its exit
 * status (ADR-029).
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

typedef struct
{
    unsigned int cbSize;
    int iWidth;
    int iHorzGap;
    int iVertGap;
    int iArrange;
} MINIMIZEDMETRICS;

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
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                  unsigned long dwStackSize,
                                                  unsigned long(__stdcall *lpStartAddress)(void *),
                                                  void *lpParameter, unsigned long dwCreationFlags,
                                                  unsigned long *lpThreadId);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                 unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall GetExitCodeThread(void *hThread, unsigned long *lpExitCode);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void *__stdcall CreateEventA(void *lpEventAttributes, int bManualReset,
                                                  int bInitialState, const char *lpName);
__declspec(dllimport) int __stdcall SetEvent(void *hEvent);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) int __stdcall IsWindow(void *hWnd);
__declspec(dllimport) int __stdcall GetMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                unsigned int wMsgFilterMax);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax,
                                                 unsigned int wRemoveMsg);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) long __stdcall RegisterShellHook(void *hwnd, unsigned long fn);
__declspec(dllimport) unsigned int __stdcall RegisterWindowMessageA(const char *lpString);
__declspec(dllimport) int __stdcall SystemParametersInfoA(unsigned int uiAction, unsigned int uiParam,
                                                          void *pvParam, unsigned int fWinIni);
__declspec(dllimport) int __stdcall SetForegroundWindow(void *hWnd);
__declspec(dllimport) void *__stdcall GetForegroundWindow(void);
__declspec(dllimport) void *__stdcall BeginPaint(void *hWnd, PAINTSTRUCT *lpPaint);
__declspec(dllimport) int __stdcall EndPaint(void *hWnd, const PAINTSTRUCT *lpPaint);

#define WM_PAINT 0x000FU
#define WM_USER 0x0400U
#define WS_POPUP 0x80000000UL
#define WS_VISIBLE 0x10000000UL
#define COLOR_WINDOW 5
#define PM_REMOVE 0x0001U
#define SPI_SETMINIMIZEDMETRICS 0x002CU
#define ARW_HIDE 0x0008
#define SHELL_HOOK_TASKMAN 3UL
#define HSHELL_WINDOWCREATED 1U
#define HSHELL_WINDOWDESTROYED 2U

#define TAKEN (WM_USER + 1)

/* More threads than the sixty-four queues there are, each given back as its thread ends. */
#define THREADS_IN_TURN 70
#define WAIT_MS 5000UL

/* The thread's window over the main one, which it uncovers as it goes. */
#define LEFT_X 20
#define LEFT_Y 20
#define LEFT_SIZE 100

static void *window_main;
static void *volatile window_left;
static void *left_ready;
static void *left_go;
static volatile long main_paints;
static RECT main_painted;
static unsigned int shellhook;
static volatile int left_created;
static volatile int left_destroyed;

static long __stdcall main_proc(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    if (message == shellhook && shellhook != 0) {
        if ((void *) lparam == window_left && window_left != 0) {
            left_created = left_created || wparam == HSHELL_WINDOWCREATED;
            left_destroyed = left_destroyed || wparam == HSHELL_WINDOWDESTROYED;
        }
        return 0;
    }
    if (message == WM_PAINT) {
        PAINTSTRUCT paint;

        BeginPaint(hwnd, &paint);
        main_painted = paint.rcPaint;
        main_paints++;
        EndPaint(hwnd, &paint);
        return 0;
    }
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static long __stdcall thread_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    if (message == WM_PAINT) {
        PAINTSTRUCT paint;

        BeginPaint(hwnd, &paint);
        EndPaint(hwnd, &paint);
        return 0;
    }
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static void register_class(const char *name, void *procedure)
{
    WNDCLASSA wc = {0};

    wc.lpfnWndProc = procedure;
    wc.hInstance = GetModuleHandleA(0);
    wc.hbrBackground = (void *) (COLOR_WINDOW + 1);
    wc.lpszClassName = name;
    RegisterClassA(&wc);
}

static void pump(void)
{
    MSG msg;

    while (PeekMessageA(&msg, 0, 0, 0, PM_REMOVE)) {
        DispatchMessageA(&msg);
    }
}

/* A window of its own, a message posted to it and taken, the window gone, then the end. */
static unsigned long __stdcall turn_thread(void *parameter)
{
    void *window = CreateWindowExA(0, "F95_TQ_THREAD", "turn", WS_POPUP, 300, 300, 40, 40, 0, 0,
                                   GetModuleHandleA(0), 0);
    MSG msg;

    (void) parameter;
    if (window == 0 || !PostMessageA(window, TAKEN, 7, 0)) {
        return 2;
    }
    if (GetMessageA(&msg, 0, 0, 0) <= 0 || msg.hwnd != window || msg.message != TAKEN ||
        msg.wParam != 7) {
        return 3;
    }
    if (!DestroyWindow(window)) {
        return 4;
    }

    return 1;
}

/* A window shown over the main one, painted, made active, and left behind as the thread ends. */
static unsigned long __stdcall left_thread(void *parameter)
{
    (void) parameter;
    window_left = CreateWindowExA(0, "F95_TQ_THREAD", "left", WS_POPUP | WS_VISIBLE, LEFT_X,
                                  LEFT_Y, LEFT_SIZE, LEFT_SIZE, 0, 0, GetModuleHandleA(0), 0);
    SetForegroundWindow(window_left);
    pump();
    SetEvent(left_ready);
    WaitForSingleObject(left_go, WAIT_MS);

    return 1;
}

static unsigned long check_in_turn(void)
{
    for (int turn = 0; turn < THREADS_IN_TURN; turn++) {
        unsigned long id = 0;
        unsigned long code = 0;
        void *thread = CreateThread(0, 0, turn_thread, 0, 0, &id);

        if (thread == 0) {
            return 0;
        }
        if (WaitForSingleObject(thread, WAIT_MS) != 0 || !GetExitCodeThread(thread, &code)) {
            CloseHandle(thread);
            return 0;
        }
        CloseHandle(thread);
        if (code != 1) {
            return 0;
        }
    }

    return APP_THREAD_QUEUES_IN_TURN;
}

/* Minimized windows hidden, as a taskbar asks, so that its listener is told (Q84HOOK 19-24). */
static void listen_as_taskbar(void)
{
    MINIMIZEDMETRICS metrics = {0};

    metrics.cbSize = sizeof(metrics);
    metrics.iWidth = 154;
    metrics.iArrange = ARW_HIDE;
    SystemParametersInfoA(SPI_SETMINIMIZEDMETRICS, sizeof(metrics), &metrics, 0);
    shellhook = RegisterWindowMessageA("SHELLHOOK");
    RegisterShellHook(window_main, SHELL_HOOK_TASKMAN);
}

static unsigned long check_left(void)
{
    unsigned long checks = 0;
    unsigned long id = 0;
    void *thread;

    listen_as_taskbar();
    left_ready = CreateEventA(0, 1, 0, 0);
    left_go = CreateEventA(0, 1, 0, 0);
    thread = CreateThread(0, 0, left_thread, 0, 0, &id);
    if (thread == 0 || WaitForSingleObject(left_ready, WAIT_MS) != 0 || window_left == 0) {
        return 0;
    }

    /* Covering a window paints nothing in it; its going does. */
    pump();

    int was_active = GetForegroundWindow() == window_left;
    int was_told = left_created;

    main_paints = 0;
    SetEvent(left_go);
    WaitForSingleObject(thread, WAIT_MS);
    for (int round = 0; round < 10 && main_paints == 0; round++) {
        pump();
        Sleep(20);
    }

    if (!IsWindow(window_left)) {
        checks |= APP_THREAD_QUEUES_LEFT;
    }
    if (main_paints != 0 && main_painted.left <= LEFT_X && main_painted.top <= LEFT_Y &&
        main_painted.right >= LEFT_X + LEFT_SIZE && main_painted.bottom >= LEFT_Y + LEFT_SIZE) {
        checks |= APP_THREAD_QUEUES_UNCOVERED;
    }
    if (was_told && left_destroyed) {
        checks |= APP_THREAD_QUEUES_TOLD;
    }
    if (was_active && GetForegroundWindow() != window_left) {
        checks |= APP_THREAD_QUEUES_ACTIVE;
    }

    CloseHandle(thread);
    CloseHandle(left_go);
    CloseHandle(left_ready);

    return checks;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;

    register_class("F95_TQ_MAIN", main_proc);
    register_class("F95_TQ_THREAD", thread_proc);
    window_main = CreateWindowExA(0, "F95_TQ_MAIN", "main", WS_POPUP | WS_VISIBLE, 0, 0, 200,
                                  200, 0, 0, GetModuleHandleA(0), 0);
    pump();

    checks |= check_in_turn();
    checks |= check_left();

    DestroyWindow(window_main);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
