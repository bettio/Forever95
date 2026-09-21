/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * Visual C++ 2.0 for Win32 and keeps the Windows spelling of the API it calls.
 * It is C89 and links no C runtime, so it neither calls the CRT nor uses any
 * construct that makes the compiler emit a runtime helper.
 */

#include "RAWTEST.H"

static DWORD WINAPI worker(LPVOID parameter)
{
    *(DWORD *) parameter = 0x00ABCDEF;
    return 123;
}

void w95t_entry(void)
{
    DWORD shared = 0;
    DWORD thread_id = 0;
    HANDLE thread;
    DWORD wait;
    DWORD code = 0;

    rawtest_begin("T01THRD");
    thread = CreateThread(NULL, 0, worker, &shared, 0, &thread_id);
    rawtest_check(thread != NULL, "created");
    if (thread != NULL) {
        wait = WaitForSingleObject(thread, 30000);
        rawtest_check_u32(wait, WAIT_OBJECT_0, "waited");
        rawtest_check(GetExitCodeThread(thread, &code) != 0, "got_exit");
        rawtest_check_u32(code, 123, "exit_code");
        rawtest_check_u32(shared, 0x00ABCDEF, "side_effect");
        rawtest_check(CloseHandle(thread) != 0, "closed");
    }
    rawtest_note_u32("thread_started", thread != NULL ? 1 : 0);
    rawtest_note_hex("tid", thread_id);
    rawtest_finish();
}
