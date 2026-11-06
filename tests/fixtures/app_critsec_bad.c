/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * EnterCriticalSection on a structure no InitializeCriticalSection ever
 * filled. Windows 95 raises an access violation, which with no handler ends
 * the process, so reaching the ExitProcess below is the failure.
 */

/* The layout of the Windows headers, which the program allocates itself. */
typedef struct
{
    void *DebugInfo;
    long LockCount;
    long RecursionCount;
    unsigned long OwningThread;
    void *LockSemaphore;
    unsigned long SpinCount;
} CRITICAL_SECTION;

__declspec(dllimport) void __stdcall EnterCriticalSection(CRITICAL_SECTION *lpCriticalSection);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);

static CRITICAL_SECTION never_made;

void mainCRTStartup(void)
{
    EnterCriticalSection(&never_made);

    ExitProcess(1);
}
