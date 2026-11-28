/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Sends to a thread waiting in MsgWaitForMultipleObjects for QS_SENDMESSAGE:
 * a second thread makes a window and waits there for an event, answering
 * each send with PeekMessageA as it is woken; the first sends it 50 messages
 * and finds each answered at once, not at the waiting thread's next look a
 * tick later (SHELL.EXE's watcher, Q98NOT's sends). The event still ends the
 * wait. It reports what it found in its exit status (ADR-029).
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
    long pt_x;
    long pt_y;
} MSG;

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                  unsigned long dwStackSize,
                                                  unsigned long(__stdcall *lpStartAddress)(void *),
                                                  void *lpParameter, unsigned long dwCreationFlags,
                                                  unsigned long *lpThreadId);
__declspec(dllimport) void *__stdcall CreateEventA(void *lpEventAttributes, int bManualReset,
                                                  int bInitialState, const char *lpName);
__declspec(dllimport) int __stdcall SetEvent(void *hEvent);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                 unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) unsigned long __stdcall GetTickCount(void);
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
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg,
                                                 unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax,
                                                 unsigned int wRemoveMsg);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) unsigned long __stdcall MsgWaitForMultipleObjects(
    unsigned long nCount, void *const *pHandles, int fWaitAll, unsigned long dwMilliseconds,
    unsigned long dwWakeMask);

#define WM_USER 0x0400U
#define PM_REMOVE 0x0001U
#define QS_SENDMESSAGE 0x0040UL
#define WAIT_OBJECT_0 0UL
#define INFINITE 0xFFFFFFFFUL
#define SENDS 50
/* Fifty sends answered at once take a few ticks; at the next look, a tick each, 500 ms. */
#define SENDS_MS 200UL

static void *ready;
static void *done;
static void *window;
static volatile int answered;
static volatile int ended_by_event;

static long __stdcall procedure(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    if (message == WM_USER) {
        answered++;
        return (long) wparam + 1;
    }

    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static unsigned long __stdcall waiter(void *parameter)
{
    MSG message;

    (void) parameter;
    window = CreateWindowExA(0, "MsgWaitSend", "", 0, 0, 0, 10, 10, 0, 0, GetModuleHandleA(0), 0);
    SetEvent(ready);
    for (;;) {
        unsigned long woke = MsgWaitForMultipleObjects(1, &done, 0, INFINITE, QS_SENDMESSAGE);

        if (woke == WAIT_OBJECT_0) {
            ended_by_event = 1;
            break;
        }
        while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
            DispatchMessageA(&message);
        }
    }
    DestroyWindow(window);

    return 0;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    WNDCLASSA window_class = {0};
    void *thread;
    int right = 1;

    window_class.lpfnWndProc = procedure;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.lpszClassName = "MsgWaitSend";
    ready = CreateEventA(0, 1, 0, 0);
    done = CreateEventA(0, 1, 0, 0);
    if (RegisterClassA(&window_class) == 0 || ready == 0 || done == 0) {
        ExitProcess(APP_CHECKS_STATUS(checks));
    }
    thread = CreateThread(0, 0, waiter, 0, 0, 0);
    WaitForSingleObject(ready, INFINITE);

    unsigned long started = GetTickCount();

    for (int index = 0; index < SENDS && window != 0; index++) {
        right = right && SendMessageA(window, WM_USER, (unsigned int) index, 0) == index + 1;
    }

    unsigned long took = GetTickCount() - started;

    if (right && answered == SENDS && took < SENDS_MS) {
        checks |= APP_MSGWAIT_SEND_AT_ONCE;
    }
    SetEvent(done);
    if (thread != 0 && WaitForSingleObject(thread, 5000) == WAIT_OBJECT_0 && ended_by_event) {
        checks |= APP_MSGWAIT_SEND_EVENT;
    }
    CloseHandle(thread);
    CloseHandle(ready);
    CloseHandle(done);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
