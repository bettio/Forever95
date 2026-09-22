/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "kernel32.h"

#include "process.h"
#include "thread.h"

/*
 * Removes its own 4 bytes of argument like every other Win32 entry point. It
 * returns only when DLLs have to hear the process end, and then not to its
 * caller: the thread leaves the gate for the detach loop instead.
 */
void WINAPI k32_ExitProcess(UINT uExitCode)
{
    process_exit(uExitCode);
}

/*
 * Frozen for the profile, so that CRT startup is deterministic. The value is
 * what Microsoft's own compatibility tooling used to make a system report
 * version 4.0, Windows 95; if a fixture ever needs another reserved-bit
 * pattern it gets a named profile rather than a quiet edit here.
 */
DWORD WINAPI k32_GetVersion(void)
{
    return 0xC0000004;
}

/*
 * Reads the field and changes nothing. A GetLastError that cleared what it
 * returned would make the error readable exactly once, and a runtime that
 * checks it twice would see the second call succeed.
 */
DWORD WINAPI k32_GetLastError(void)
{
    return thread_last_error();
}

/*
 * Any value is stored as given: Win32 lets a program keep its own codes there,
 * and FS:[0x0C] has to read back exactly what was set (ADR-013).
 */
void WINAPI k32_SetLastError(DWORD dwErrCode)
{
    thread_set_last_error(dwErrCode);
}
