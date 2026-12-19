/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The suspend-send program: a worker waits in GetMessageA with a window of its
 * own and is suspended there. A message another thread sends it then waits,
 * its window procedure not run, until the worker is resumed: no code of a
 * suspended thread runs, a call the system makes into it included. It
 * reports what it found in its exit status (ADR-029).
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
                                                   unsigned long dwStackSize,
                                                   unsigned long(__stdcall *lpStartAddress)(void *),
                                                   void *lpParameter, unsigned long dwCreationFlags,
                                                   unsigned long *lpThreadId);
__declspec(dllimport) void *__stdcall CreateEventA(void *lpEventAttributes, int bManualReset,
                                                   int bInitialState, const char *lpName);
__declspec(dllimport) int __stdcall SetEvent(void *hEvent);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) unsigned long __stdcall SuspendThread(void *hThread);
__declspec(dllimport) unsigned long __stdcall ResumeThread(void *hThread);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);

__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                      const char *lpClassName,
                                                      const char *lpWindowName,
                                                      unsigned long dwStyle, int X, int Y,
                                                      int nWidth, int nHeight, void *hWndParent,
                                                      void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                    unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall GetMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                unsigned int wMsgFilterMax);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg,
                                                  unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall PostThreadMessageA(unsigned long idThread, unsigned int Msg,
                                                       unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);

#define WAIT_OBJECT_0 0UL
#define WAIT_TIMEOUT 0x102UL
#define WM_QUIT 0x0012U
#define WM_USER 0x0400U
#define ANSWER 0x5A5AL

static void *ready;
static void *window;
static volatile long procedure_runs;
static volatile long send_answer;

static long __stdcall procedure(void *hwnd, unsigned int message, unsigned int wParam, long lParam)
{
    if (message == WM_USER) {
        procedure_runs++;
        return ANSWER;
    }

    return DefWindowProcA(hwnd, message, wParam, lParam);
}

static unsigned long __stdcall worker(void *parameter)
{
    MSG msg;

    (void) parameter;
    window = CreateWindowExA(0, "SuspendSend", "", 0, 0, 0, 10, 10, 0, 0, GetModuleHandleA(0), 0);
    SetEvent(ready);
    while (GetMessageA(&msg, 0, 0, 0) > 0) {
        DispatchMessageA(&msg);
    }
    DestroyWindow(window);

    return 0;
}

static unsigned long __stdcall sender(void *parameter)
{
    (void) parameter;
    send_answer = SendMessageA(window, WM_USER, 0, 0);

    return 0;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    WNDCLASSA wc = {0};
    unsigned long worker_id;
    unsigned long sender_id;
    void *thread;
    void *send_thread;

    wc.lpfnWndProc = (void *) procedure;
    wc.hInstance = GetModuleHandleA(0);
    wc.lpszClassName = "SuspendSend";
    ready = CreateEventA(0, 1, 0, 0);
    if (RegisterClassA(&wc) == 0 || ready == 0) {
        ExitProcess(APP_CHECKS_STATUS(checks));
    }
    thread = CreateThread(0, 0, worker, 0, 0, &worker_id);
    if (thread == 0 || WaitForSingleObject(ready, 5000) != WAIT_OBJECT_0 || window == 0) {
        ExitProcess(APP_CHECKS_STATUS(checks));
    }

    /* Long enough for the worker to be waiting inside GetMessageA, in the kernel. */
    Sleep(100);
    if (SuspendThread(thread) != 0) {
        ExitProcess(APP_CHECKS_STATUS(checks));
    }
    send_thread = CreateThread(0, 0, sender, 0, 0, &sender_id);
    if (send_thread != 0 && WaitForSingleObject(send_thread, 300) == WAIT_TIMEOUT &&
        procedure_runs == 0) {
        checks |= APP_SUSPENDSEND_HELD;
    }
    if (ResumeThread(thread) == 1 && send_thread != 0 &&
        WaitForSingleObject(send_thread, 5000) == WAIT_OBJECT_0 && procedure_runs == 1 &&
        send_answer == ANSWER) {
        checks |= APP_SUSPENDSEND_DELIVERED;
    }
    if (PostThreadMessageA(worker_id, WM_QUIT, 0, 0) &&
        WaitForSingleObject(thread, 5000) == WAIT_OBJECT_0) {
        checks |= APP_SUSPENDSEND_ENDED;
    }
    CloseHandle(send_thread);
    CloseHandle(thread);
    CloseHandle(ready);

    SetLastError(0);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
