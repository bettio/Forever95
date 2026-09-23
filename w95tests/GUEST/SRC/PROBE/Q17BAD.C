/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * Visual C++ 2.0 for Win32 and keeps the Windows spelling of the API it calls.
 * It is C89 and links no C runtime.
 */

/*
 * What the heap, Global* and Local* do with arguments that are wrong: NULL,
 * a pointer to the stack, a block already freed, a header overwritten, a
 * handle that is no handle. Any of these may fault inside Windows 95 or
 * damage the heap for every later call, so each case runs in a new process
 * started with "/case <n>". The child writes one case line and exits 0; the
 * parent then writes how the child ended (its exit code, or that it had to be
 * stopped). Q17HEAP holds the well-formed calls, and imports no
 * CreateProcessA, so that it can run where processes cannot be started.
 */

#include "PROBE.H"

#define Q17B_CASE_ARGUMENT "/case"
#define Q17B_SENTINEL 0xDEAD0017UL
#define Q17B_WAIT_MS 10000
#define Q17B_STOPPED 0xDEADDEADUL
#define Q17B_CASES 22

static HANDLE q17b_heap;

static void q17b_line(DWORD number, const char *name, DWORD result)
{
    probe_start("case");
    probe_u32("n", number);
    probe_str("name", name);
    probe_hex("r", result);
    probe_hex("err", GetLastError());
    probe_end();
}

static void *q17b_freed(DWORD size)
{
    void *block = HeapAlloc(q17b_heap, 0, size);

    HeapFree(q17b_heap, 0, block);
    return block;
}

static void q17b_case(DWORD number)
{
    DWORD local[8];
    DWORD result = 0;
    const char *name = "none";
    void *block;
    HGLOBAL handle;

    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS);
    q17b_heap = GetProcessHeap();
    probe_zero(local, sizeof(local));
    local[0] = 64;
    local[1] = 64;
    local[2] = 64;
    local[3] = 64;
    block = NULL;

    switch (number) {
    case 1:
        name = "free_null";
        SetLastError(Q17B_SENTINEL);
        result = (DWORD) HeapFree(q17b_heap, 0, NULL);
        break;
    case 2:
        name = "free_stack";
        SetLastError(Q17B_SENTINEL);
        result = (DWORD) HeapFree(q17b_heap, 0, &local[4]);
        break;
    case 3:
        name = "free_twice";
        block = q17b_freed(32);
        SetLastError(Q17B_SENTINEL);
        result = (DWORD) HeapFree(q17b_heap, 0, block);
        break;
    case 4:
        name = "size_stack";
        SetLastError(Q17B_SENTINEL);
        result = HeapSize(q17b_heap, 0, &local[4]);
        break;
    case 5:
        name = "size_freed";
        block = q17b_freed(32);
        SetLastError(Q17B_SENTINEL);
        result = HeapSize(q17b_heap, 0, block);
        break;
    case 6:
        name = "realloc_stack";
        SetLastError(Q17B_SENTINEL);
        result = (DWORD) HeapReAlloc(q17b_heap, 0, &local[4], 64);
        break;
    case 7:
        name = "realloc_null";
        SetLastError(Q17B_SENTINEL);
        result = (DWORD) HeapReAlloc(q17b_heap, 0, NULL, 64);
        break;
    case 8:
        name = "free_null_heap";
        block = HeapAlloc(q17b_heap, 0, 32);
        SetLastError(Q17B_SENTINEL);
        result = (DWORD) HeapFree(NULL, 0, block);
        break;
    case 9:
        name = "alloc_null_heap";
        SetLastError(Q17B_SENTINEL);
        result = (DWORD) HeapAlloc(NULL, 0, 32);
        break;
    case 10:
        name = "alloc_stack_heap";
        SetLastError(Q17B_SENTINEL);
        result = (DWORD) HeapAlloc((HANDLE) &local[0], 0, 32);
        break;
    case 11:
        name = "free_header_zeroed";
        block = HeapAlloc(q17b_heap, 0, 32);
        if (block != NULL) {
            ((DWORD *) block)[-1] = 0;
            ((DWORD *) block)[-2] = 0;
        }
        SetLastError(Q17B_SENTINEL);
        result = (DWORD) HeapFree(q17b_heap, 0, block);
        break;
    case 12:
        name = "alloc_after_overrun";
        block = HeapAlloc(q17b_heap, 0, 32);
        if (block != NULL) {
            DWORD index;

            for (index = 0; index < 16; index++) {
                ((DWORD *) block)[index] = 0x41414141UL;
            }
        }
        SetLastError(Q17B_SENTINEL);
        result = (DWORD) HeapAlloc(q17b_heap, 0, 32);
        break;
    case 13:
        name = "gfree_stack";
        SetLastError(Q17B_SENTINEL);
        result = (DWORD) GlobalFree((HGLOBAL) &local[4]);
        break;
    case 14:
        name = "glock_bogus";
        SetLastError(Q17B_SENTINEL);
        result = (DWORD) GlobalLock((HGLOBAL) 0x12345678UL);
        break;
    case 15:
        name = "gfree_twice";
        handle = GlobalAlloc(GMEM_MOVEABLE, 32);
        GlobalFree(handle);
        SetLastError(Q17B_SENTINEL);
        result = (DWORD) GlobalFree(handle);
        break;
    case 16:
        name = "glock_freed";
        handle = GlobalAlloc(GMEM_MOVEABLE, 32);
        GlobalFree(handle);
        SetLastError(Q17B_SENTINEL);
        result = (DWORD) GlobalLock(handle);
        break;
    case 17:
        name = "gfree_null";
        SetLastError(Q17B_SENTINEL);
        result = (DWORD) GlobalFree(NULL);
        break;
    case 18:
        name = "lfree_null";
        SetLastError(Q17B_SENTINEL);
        result = (DWORD) LocalFree(NULL);
        break;
    case 19:
        name = "gsize_stack";
        SetLastError(Q17B_SENTINEL);
        result = GlobalSize((HGLOBAL) &local[4]);
        break;
    case 20:
        name = "gunlock_unlocked";
        handle = GlobalAlloc(GMEM_MOVEABLE, 32);
        SetLastError(Q17B_SENTINEL);
        result = (DWORD) GlobalUnlock(handle);
        break;
    case 21:
        name = "gsize_freed";
        handle = GlobalAlloc(GMEM_MOVEABLE, 32);
        GlobalFree(handle);
        SetLastError(Q17B_SENTINEL);
        result = GlobalSize(handle);
        break;
    case 22:
        name = "grealloc_freed";
        handle = GlobalAlloc(GMEM_MOVEABLE, 32);
        GlobalFree(handle);
        SetLastError(Q17B_SENTINEL);
        result = (DWORD) GlobalReAlloc(handle, 64, GMEM_MOVEABLE);
        break;
    default:
        break;
    }
    q17b_line(number, name, result);
    probe_start("case_end");
    probe_u32("n", number);
    probe_end();
    ExitProcess(0);
}

static void q17b_parent(void)
{
    static const char word[] = Q17B_CASE_ARGUMENT " ";
    char arguments[32];
    PROCESS_INFORMATION process;
    DWORD length;
    DWORD number;
    DWORD code;
    DWORD waited;

    for (number = 1; number <= Q17B_CASES; number++) {
        length = 0;
        while (word[length] != '\0') {
            arguments[length] = word[length];
            length++;
        }
        probe_format_hex(arguments, length, number);
        probe_check(probe_spawn_self(arguments, &process), "spawned");
        if (process.hProcess == NULL) {
            probe_finish();
        }
        waited = WaitForSingleObject(process.hProcess, Q17B_WAIT_MS);
        code = 0;
        if (waited == WAIT_TIMEOUT) {
            TerminateProcess(process.hProcess, Q17B_STOPPED);
            WaitForSingleObject(process.hProcess, Q17B_WAIT_MS);
        }
        GetExitCodeProcess(process.hProcess, &code);
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
        probe_start("ended");
        probe_u32("n", number);
        probe_u32("stopped", waited == WAIT_TIMEOUT);
        probe_hex("code", code);
        probe_end();
    }
    probe_finish();
}

void w95t_entry(void)
{
    probe_begin("Q17BAD");
    if (probe_has_argument(Q17B_CASE_ARGUMENT)) {
        q17b_case(probe_argument_hex(Q17B_CASE_ARGUMENT));
    }
    q17b_parent();
}
