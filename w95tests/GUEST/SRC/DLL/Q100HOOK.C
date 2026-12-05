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
 * Q100CBT's hook DLL. Q100CBTG installs its WH_CBT procedure for every thread
 * of the machine, so Windows 95 maps this DLL into each process whose thread
 * meets a hooked event, Program Manager's and the console's among them. A
 * fault here would end that process, so the procedure only writes a record
 * into the mapping Q100HKSH, which Q100CBT makes before the hook goes in, and
 * passes the call on: which process called, with which code and wParam.
 * lParam points into the calling process and is never read. Each process that
 * attaches the DLL is listed too.
 *
 * Q100WORD loads it as a second module of its own process, an instance other
 * than the program's for RegisterClassA and UnregisterClassA. The mapping is
 * not there then, and the DLL records nothing.
 *
 * The layout below is Q100CBT.C's Q100CHookShare, field for field.
 */

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#define Q100H_SHARE_NAME "Q100HKSH"
#define Q100H_RECORDS 192
#define Q100H_ATTACHES 16

typedef struct Q100HookRecord
{
    DWORD pid;
    DWORD code;
    DWORD wparam;
} Q100HookRecord;

typedef struct Q100HookShare
{
    LONG lock;
    HHOOK hook;
    DWORD count;
    DWORD dropped;
    DWORD attach_count;
    DWORD attaches[Q100H_ATTACHES];
    Q100HookRecord records[Q100H_RECORDS];
} Q100HookShare;

/* Per process: each process that maps the DLL opens the mapping for itself. */
static HANDLE q100h_mapping;
static Q100HookShare *q100h_share;
static int q100h_tried;

static Q100HookShare *q100h_open(void)
{
    if (q100h_share == NULL && !q100h_tried) {
        q100h_tried = 1;
        q100h_mapping = OpenFileMappingA(FILE_MAP_WRITE, FALSE, Q100H_SHARE_NAME);
        if (q100h_mapping != NULL) {
            q100h_share = (Q100HookShare *) MapViewOfFile(q100h_mapping, FILE_MAP_WRITE, 0, 0, 0);
        }
    }
    return q100h_share;
}

/*
 * Windows 95's InterlockedExchange answers the old value; only the increment is cut short. The
 * hook runs in every process: one that died holding the lock must not stall all the others, so
 * after a while the record is dropped instead.
 */
static int q100h_lock(Q100HookShare *share)
{
    DWORD tries;

    for (tries = 0; tries < 2000; tries++) {
        if (InterlockedExchange(&share->lock, 1) == 0) {
            return 1;
        }
        Sleep(0);
    }
    return 0;
}

static void q100h_unlock(Q100HookShare *share)
{
    InterlockedExchange(&share->lock, 0);
}

LRESULT CALLBACK Q100HookCbt(int code, WPARAM wparam, LPARAM lparam)
{
    Q100HookShare *share = q100h_open();
    HHOOK hook = NULL;

    if (share != NULL && q100h_lock(share)) {
        if (share->count < Q100H_RECORDS) {
            share->records[share->count].pid = GetCurrentProcessId();
            share->records[share->count].code = (DWORD) code;
            share->records[share->count].wparam = (DWORD) wparam;
            share->count++;
        } else {
            share->dropped++;
        }
        hook = share->hook;
        q100h_unlock(share);
    } else if (share != NULL) {
        hook = share->hook;
    }
    return CallNextHookEx(hook, code, wparam, lparam);
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID reserved)
{
    Q100HookShare *share;

    (void) instance;
    (void) reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        share = q100h_open();
        if (share != NULL && q100h_lock(share)) {
            if (share->attach_count < Q100H_ATTACHES) {
                share->attaches[share->attach_count] = GetCurrentProcessId();
            }
            share->attach_count++;
            q100h_unlock(share);
        }
    } else if (reason == DLL_PROCESS_DETACH) {
        if (q100h_share != NULL) {
            UnmapViewOfFile(q100h_share);
            q100h_share = NULL;
        }
        if (q100h_mapping != NULL) {
            CloseHandle(q100h_mapping);
            q100h_mapping = NULL;
        }
    }
    return TRUE;
}
