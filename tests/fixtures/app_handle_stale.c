/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The TG20 stale handle program. It opens a thread handle, closes it, and
 * keeps creating and closing threads until a new handle lands in the same
 * slot of the table. That handle must have a value of its own, and every
 * call handed the closed value must refuse it rather than reach the new
 * thread. A thread handle is also refused by WriteFile, which takes devices
 * only.
 */

#include "app_checks.h"

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                   unsigned long dwStackSize,
                                                   unsigned long(__stdcall *lpStartAddress)(void *),
                                                   void *lpParameter, unsigned long dwCreationFlags,
                                                   unsigned long *lpThreadId);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall GetExitCodeThread(void *hThread, unsigned long *lpExitCode);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) int __stdcall WriteFile(void *hFile, const void *lpBuffer,
                                              unsigned long nNumberOfBytesToWrite,
                                              unsigned long *lpNumberOfBytesWritten,
                                              void *lpOverlapped);

#define INFINITE 0xFFFFFFFFUL
#define WAIT_OBJECT_0 0UL
#define WAIT_FAILED 0xFFFFFFFFUL
#define ERROR_INVALID_HANDLE 6UL

/* More cycles than the table has slots: the slot has to come back by then. */
#define MAX_CYCLES 256UL

#define SLOT(handle) ((unsigned long) (handle) & 0xFFFUL)

static unsigned long __stdcall worker(void *argument)
{
    return (unsigned long) argument;
}

static void *finished_thread(unsigned long code)
{
    void *thread = CreateThread(0, 0, worker, (void *) code, 0, 0);

    if (thread != 0) {
        WaitForSingleObject(thread, INFINITE);
    }

    return thread;
}

static unsigned long check_stale(void *closed)
{
    unsigned long code = 0;
    unsigned long refused = 0;

    if (WaitForSingleObject(closed, 0) == WAIT_FAILED && GetLastError() == ERROR_INVALID_HANDLE) {
        refused++;
    }

    if (!GetExitCodeThread(closed, &code) && GetLastError() == ERROR_INVALID_HANDLE) {
        refused++;
    }

    if (!CloseHandle(closed) && GetLastError() == ERROR_INVALID_HANDLE) {
        refused++;
    }

    return refused == 3 ? APP_HANDLE_STALE_REFUSED : 0;
}

void mainCRTStartup(void)
{
    unsigned long bits = 0;
    unsigned long code = 0;
    unsigned long written = 0;
    unsigned long cycle;
    void *closed = finished_thread(1);
    void *reused = 0;

    if (closed == 0 || !CloseHandle(closed)) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }

    for (cycle = 0; cycle < MAX_CYCLES && reused == 0; cycle++) {
        void *thread = finished_thread(2);

        if (thread == 0) {
            break;
        }

        if (SLOT(thread) == SLOT(closed)) {
            reused = thread;
        } else {
            CloseHandle(thread);
        }
    }

    if (reused != 0) {
        bits |= APP_HANDLE_REUSED;
    }

    if (reused != 0 && reused != closed) {
        bits |= APP_HANDLE_DISTINCT;
    }

    bits |= check_stale(closed);

    if (reused != 0 && GetExitCodeThread(reused, &code) && code == 2) {
        bits |= APP_HANDLE_NEW_WORKS;
    }

    if (reused != 0 && !WriteFile(reused, "x", 1, &written, 0) &&
        GetLastError() == ERROR_INVALID_HANDLE) {
        bits |= APP_HANDLE_TYPE_CHECKED;
    }

    if (reused != 0 && !CloseHandle(reused)) {
        bits &= ~APP_HANDLE_NEW_WORKS;
    }

    ExitProcess(APP_CHECKS_STATUS(bits));
}
