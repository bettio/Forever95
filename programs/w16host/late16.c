/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Calls into 16-bit code that come from another thread: WINMM's, when a timer
 * is due or a buffer has played. Windows 3.1 makes them at an interrupt,
 * whatever the program does at that moment. Here 16-bit code runs on the
 * program's own thread alone, so a call waits until the program calls
 * something or looks for a message, which a hidden window of the host's has
 * it do. A program that does neither, but waits in a loop for the call to
 * change something, waits for ever (PROVISIONAL).
 */

#include "w16_win32.h"

#define WINDOW_CLASS "W16HOST.Late"
#define WM_LATE 0x0401U

static struct
{
    W16Host *host;
    HWND window;
    CRITICAL_SECTION lock;
    W16Late *first;
    W16Late *last;
    /* Whether the program's thread is making them, so that none starts inside another. */
    bool making;
} late;

void w16_late_lock(void)
{
    EnterCriticalSection(&late.lock);
}

void w16_late_unlock(void)
{
    LeaveCriticalSection(&late.lock);
}

static W16Late *take_first(void)
{
    W16Late *call;

    w16_late_lock();
    call = late.first;
    if (call != NULL) {
        late.first = call->next;
        call->waits = false;
    }
    if (late.first == NULL) {
        late.host->late_calls = NULL;
    }
    w16_late_unlock();

    return call;
}

/* W16Host's late_calls: all that wait, on the 16-bit stack @p stack names. */
static void make_all(W16Host *host, const GuestRegs *stack)
{
    W16Late *call;

    if (late.making) {
        return;
    }
    late.making = true;
    while ((call = take_first()) != NULL) {
        call->make(host, stack, call);
    }
    late.making = false;
}

static LRESULT WINAPI window_procedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_LATE) {
        GuestRegs stack = {0};

        if (late.host->live_entries != 0) {
            stack.ss = late.host->vm->stack_ss;
            stack.esp = late.host->vm->stack_esp;
            make_all(late.host, &stack);
        }
        return 0;
    }

    return DefWindowProcA(window, message, wparam, lparam);
}

bool w16_late_ready(W16Host *host)
{
    if (late.window == NULL) {
        WNDCLASSA class = {.lpfnWndProc = window_procedure,
                           .hInstance = GetModuleHandleA(NULL),
                           .lpszClassName = WINDOW_CLASS};

        late.host = host;
        InitializeCriticalSection(&late.lock);
        (void) RegisterClassA(&class);
        late.window =
            CreateWindowExA(0, WINDOW_CLASS, "", 0, 0, 0, 0, 0, NULL, NULL, class.hInstance, NULL);
    }

    return late.window != NULL;
}

void w16_late_ask(W16Late *call)
{
    bool first = false;

    w16_late_lock();
    if (!call->waits) {
        first = late.first == NULL;
        call->waits = true;
        call->next = NULL;
        if (first) {
            late.first = call;
        } else {
            late.last->next = call;
        }
        late.last = call;
        late.host->late_calls = make_all;
    }
    w16_late_unlock();
    if (first) {
        (void) PostMessageA(late.window, WM_LATE, 0, 0);
    }
}

bool w16_late_message(MSG *message, bool taken)
{
    if (late.window == NULL || message->hwnd != late.window) {
        return false;
    }
    if (taken || PeekMessageA(message, late.window, 0, 0, PM_REMOVE)) {
        (void) DispatchMessageA(message);
    }

    return true;
}
