/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * USER32's calls MFC's DLLs import for queues and DDE: PostThreadMessageA to
 * this thread and to another, WaitMessage coming back for a message already
 * there and for one another thread posts while it waits, SetMessageQueue and
 * ReuseDDElParam. It reports through its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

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

typedef unsigned long(__stdcall *THREAD_START)(void *parameter);

__declspec(dllimport) void *__stdcall GlobalAlloc(unsigned int uFlags, unsigned long dwBytes);
__declspec(dllimport) unsigned long __stdcall GetCurrentThreadId(void);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void *__stdcall CreateThread(void *attributes, unsigned long stack_size,
                                                  THREAD_START start, void *parameter,
                                                  unsigned long flags, unsigned long *thread_id);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *handle,
                                                                  unsigned long milliseconds);
__declspec(dllimport) void *__stdcall CreateEventA(void *attributes, int manual_reset,
                                                  int initial_state, const char *name);
__declspec(dllimport) int __stdcall SetEvent(void *event);
__declspec(dllimport) int __stdcall CloseHandle(void *handle);
__declspec(dllimport) void __stdcall Sleep(unsigned long milliseconds);
__declspec(dllimport) int __stdcall PostThreadMessageA(unsigned long idThread, unsigned int Msg,
                                                       unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall WaitMessage(void);
__declspec(dllimport) int __stdcall SetMessageQueue(int cMessagesMax);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax, unsigned int wRemoveMsg);
__declspec(dllimport) int __stdcall GetMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                unsigned int wMsgFilterMax);
__declspec(dllimport) long __stdcall PackDDElParam(unsigned int msg, unsigned int uiLo,
                                                   unsigned int uiHi);
__declspec(dllimport) int __stdcall UnpackDDElParam(unsigned int msg, long lParam,
                                                    unsigned int *puiLo, unsigned int *puiHi);
__declspec(dllimport) long __stdcall ReuseDDElParam(long lParam, unsigned int msgIn,
                                                    unsigned int msgOut, unsigned int uiLo,
                                                    unsigned int uiHi);

#define WM_USER 0x0400U
#define WM_DDE_ACK 0x03E4U
#define WM_DDE_EXECUTE 0x03E8U
#define GMEM_MOVEABLE 0x0002U
#define GMEM_DDESHARE 0x2000U
#define PM_NOREMOVE 0
#define PM_REMOVE 1
#define INFINITE 0xFFFFFFFFUL
#define ERROR_INVALID_THREAD_ID 1444UL

static unsigned long checks;
static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static unsigned long main_thread;
static void *worker_ready;
static unsigned long worker_heard;

/* A thread with a queue of its own, waiting for one message there. */
static unsigned long __stdcall listener(void *parameter)
{
    MSG message;

    (void) parameter;
    PeekMessageA(&message, 0, 0, 0, PM_NOREMOVE);
    SetEvent(worker_ready);
    if (GetMessageA(&message, 0, 0, 0) > 0 && message.hwnd == 0 &&
        message.message == WM_USER + 8 && message.wParam == 3 && message.lParam == 4) {
        worker_heard = 1;
    }

    return 0;
}

/* A thread that posts to the main one while the main one waits. */
static unsigned long __stdcall poster(void *parameter)
{
    (void) parameter;
    Sleep(50);
    PostThreadMessageA(main_thread, WM_USER + 9, 0, 0);

    return 0;
}

static int post_thread_right(void)
{
    MSG message;
    int own;
    int nowhere;
    unsigned long nowhere_error;
    unsigned long listener_id;
    void *thread;

    CALL(own = PostThreadMessageA(main_thread, WM_USER + 7, 1, 2));
    if (!own || !PeekMessageA(&message, 0, 0, 0, PM_REMOVE) || message.hwnd != 0 ||
        message.message != WM_USER + 7 || message.wParam != 1 || message.lParam != 2) {
        return 0;
    }

    CALL(nowhere = PostThreadMessageA(0x7FFF, WM_USER, 0, 0));
    nowhere_error = GetLastError();
    if (nowhere || nowhere_error != ERROR_INVALID_THREAD_ID) {
        return 0;
    }

    worker_ready = CreateEventA(0, 1, 0, 0);
    thread = CreateThread(0, 0, listener, 0, 0, &listener_id);
    WaitForSingleObject(worker_ready, INFINITE);
    PostThreadMessageA(listener_id, WM_USER + 8, 3, 4);
    WaitForSingleObject(thread, INFINITE);
    CloseHandle(thread);
    CloseHandle(worker_ready);

    return worker_heard;
}

static int wait_message_right(void)
{
    MSG message;
    void *thread;
    unsigned long id;
    int at_once;
    int later;

    PostThreadMessageA(main_thread, WM_USER + 10, 0, 0);
    CALL(at_once = WaitMessage());
    if (!at_once || !PeekMessageA(&message, 0, 0, 0, PM_REMOVE) ||
        message.message != WM_USER + 10) {
        return 0;
    }

    thread = CreateThread(0, 0, poster, 0, 0, &id);
    CALL(later = WaitMessage());
    WaitForSingleObject(thread, INFINITE);
    CloseHandle(thread);

    return later && PeekMessageA(&message, 0, 0, 0, PM_REMOVE) && message.message == WM_USER + 9;
}

/* As MFC acknowledges a command: the EXECUTE's lParam reused for the ACK naming its block. */
static int dde_reuse_right(void)
{
    void *command = GlobalAlloc(GMEM_MOVEABLE | GMEM_DDESHARE, 16);
    long packed;
    long reused;
    unsigned int low = 0;
    unsigned int high = 0;

    CALL(packed = PackDDElParam(WM_DDE_EXECUTE, 0, (unsigned int) command));
    CALL(reused = ReuseDDElParam(packed, WM_DDE_EXECUTE, WM_DDE_ACK, 0x8000, (unsigned int) command));

    return command != 0 && UnpackDDElParam(WM_DDE_ACK, reused, &low, &high) && low == 0x8000 &&
           high == (unsigned int) command;
}

void mainCRTStartup(void)
{
    int set;

    main_thread = GetCurrentThreadId();

    if (post_thread_right()) {
        checks |= APP_GUI_UQUEUE_POST_THREAD;
    }
    if (wait_message_right()) {
        checks |= APP_GUI_UQUEUE_WAIT_MESSAGE;
    }
    CALL(set = SetMessageQueue(100));
    if (set) {
        checks |= APP_GUI_UQUEUE_SET_QUEUE;
    }
    if (dde_reuse_right()) {
        checks |= APP_GUI_UQUEUE_DDE_REUSE;
    }
    if (stack_balanced) {
        checks |= APP_GUI_UQUEUE_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
