/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A thread of eight windows, a frame and seven hidden ones, that looks at no
 * message while another thread takes the foreground and gives it back, once
 * and then forty times over. When it looks again each window has been told
 * every time and in order, and the frame is active and has the keyboard. One
 * more thread, and then the program itself, end with such messages still
 * waiting for them. It reports through its exit status (ADR-029).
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

__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                   unsigned long dwStackSize, void *lpStartAddress,
                                                   void *lpParameter, unsigned long dwCreationFlags,
                                                   unsigned long *lpThreadId);
__declspec(dllimport) void *__stdcall CreateEventA(void *lpEventAttributes, int bManualReset,
                                                  int bInitialState, const char *lpName);
__declspec(dllimport) int __stdcall SetEvent(void *hEvent);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int min,
                                                 unsigned int max, unsigned int remove);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) int __stdcall SetForegroundWindow(void *hWnd);
__declspec(dllimport) void *__stdcall GetForegroundWindow(void);
__declspec(dllimport) void *__stdcall GetFocus(void);

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define SW_SHOW 5
#define SW_SHOWNOACTIVATE 4
#define PM_REMOVE 0x0001U
#define WM_ACTIVATE 0x0006U
#define WM_ACTIVATEAPP 0x001CU
#define WM_NCACTIVATE 0x0086U
#define WAIT_MS 20000UL

#define WINDOWS 8
#define MANY 40

/* What a window was told of being active: how often, and whether off and on took turns. */
typedef struct
{
    int count;
    int out_of_turn;
} Told;

static void *busy[WINDOWS];
static Told application[WINDOWS];
static Told caption;
static Told active;

static void *front;
static void *leaving;
static void *ready;
static void *asked;
static void *done;
static void *leave;
static volatile int rounds;

static void note(Told *told, int on)
{
    if (on != told->count % 2) {
        told->out_of_turn++;
    }
    told->count++;
}

static long __stdcall procedure(void *window, unsigned int message, unsigned int wparam,
                                long lparam)
{
    for (int index = 0; index < WINDOWS; index++) {
        if (window != busy[index]) {
            continue;
        }
        if (message == WM_ACTIVATEAPP) {
            note(&application[index], wparam != 0);
        } else if (index == 0 && message == WM_NCACTIVATE) {
            note(&caption, wparam != 0);
        } else if (index == 0 && message == WM_ACTIVATE) {
            note(&active, (wparam & 0xFFFFU) != 0);
        }
    }

    return DefWindowProcA(window, message, wparam, lparam);
}

static void *make_window(const char *title, int x)
{
    return CreateWindowExA(0, "F95_BUSY", title, WS_OVERLAPPEDWINDOW, x, 20, 200, 120, 0, 0,
                           GetModuleHandleA(0), 0);
}

static void look(void)
{
    MSG message;

    while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
        DispatchMessageA(&message);
    }
}

/* The foreground taken from a window and given back to it, that many times. */
static void take_and_give(void *window, int times)
{
    for (int round = 0; round < times; round++) {
        SetForegroundWindow(front);
        SetForegroundWindow(window);
    }
}

static unsigned long __stdcall front_thread(void *unused)
{
    (void) unused;
    front = make_window("front", 240);
    ShowWindow(front, SW_SHOWNOACTIVATE);
    SetEvent(ready);
    while (WaitForSingleObject(asked, WAIT_MS) == 0 && rounds != 0) {
        take_and_give(busy[0], rounds);
        SetEvent(done);
    }

    return 0;
}

/* Eight windows too, and its thread ends without having looked. */
static unsigned long __stdcall leaving_thread(void *unused)
{
    (void) unused;
    for (int index = 1; index < WINDOWS; index++) {
        make_window("hidden", 0);
    }
    leaving = make_window("leaving", 440);
    ShowWindow(leaving, SW_SHOW);
    SetEvent(ready);
    WaitForSingleObject(leave, WAIT_MS);

    return 0;
}

static int ask_rounds(int times)
{
    rounds = times;
    SetEvent(asked);

    return WaitForSingleObject(done, WAIT_MS) == 0;
}

static int told_all(int times)
{
    int right = caption.count == 2 * times && caption.out_of_turn == 0 &&
                active.count == 2 * times && active.out_of_turn == 0;

    for (int index = 0; index < WINDOWS; index++) {
        right = right && application[index].count == 2 * times &&
                application[index].out_of_turn == 0;
    }

    return right;
}

static int frame_active(void)
{
    return GetForegroundWindow() == busy[0] && GetFocus() == busy[0];
}

static void *start(void *procedure_of_thread)
{
    unsigned long id;

    return CreateThread(0, 0, procedure_of_thread, 0, 0, &id);
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class = {0};
    unsigned long checks = 0;

    window_class.lpfnWndProc = (void *) procedure;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.lpszClassName = "F95_BUSY";
    RegisterClassA(&window_class);
    ready = CreateEventA(0, 0, 0, 0);
    asked = CreateEventA(0, 0, 0, 0);
    done = CreateEventA(0, 0, 0, 0);
    leave = CreateEventA(0, 0, 0, 0);

    void *windows[WINDOWS];

    for (int index = 1; index < WINDOWS; index++) {
        windows[index] = make_window("hidden", 0);
    }
    windows[0] = make_window("busy", 20);
    ShowWindow(windows[0], SW_SHOW);
    look();
    /* From here on it counts what they are told. */
    for (int index = 0; index < WINDOWS; index++) {
        busy[index] = windows[index];
    }

    void *other = start((void *) front_thread);

    if (WaitForSingleObject(ready, WAIT_MS) == 0 && frame_active() && told_all(0)) {
        checks |= APP_GUI_BUSY_FIRST;
    }
    if (ask_rounds(1)) {
        look();
        checks |= told_all(1) ? APP_GUI_BUSY_TOLD : 0;
        checks |= frame_active() ? APP_GUI_BUSY_ACTIVE : 0;
    }
    if (ask_rounds(MANY)) {
        look();
        checks |= told_all(1 + MANY) ? APP_GUI_BUSY_MANY_TOLD : 0;
        checks |= frame_active() ? APP_GUI_BUSY_MANY_ACTIVE : 0;
    }

    void *gone = start((void *) leaving_thread);

    if (WaitForSingleObject(ready, WAIT_MS) == 0) {
        take_and_give(leaving, 2);
        SetEvent(leave);
        if (WaitForSingleObject(gone, WAIT_MS) == 0) {
            checks |= APP_GUI_BUSY_LEFT;
        }
    }
    CloseHandle(gone);

    /* The program ends with this thread's messages waiting. */
    ask_rounds(2);
    CloseHandle(other);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
