/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "kernel32.h"

#include "handle_table.h"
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

/*
 * The pseudo-handles Windows 95 hands out (Q53GAME pseudo): the same values in
 * every process and thread, meaning whoever asks. Closing one is TRUE and
 * does nothing.
 */
DWORD WINAPI k32_GetCurrentProcess(void)
{
    return K32_PSEUDO_PROCESS;
}

DWORD WINAPI k32_GetCurrentThread(void)
{
    return K32_PSEUDO_THREAD;
}

static bool names_own_process(DWORD handle)
{
    if (handle == K32_PSEUDO_PROCESS) {
        return true;
    }

    const Win32HandleEntry *entry = handle_table_find(process_handles(), handle);

    return entry != NULL && entry->type == Win32HandleProcess && entry->object == process_current();
}

/*
 * Only within the running process, the one any program here can name. A
 * pseudo-handle gives a real handle to the same process or thread (Q53GAME
 * dup), and a value that names nothing is error 6.
 */
BOOL WINAPI k32_DuplicateHandle(DWORD hSourceProcessHandle, DWORD hSourceHandle,
                                DWORD hTargetProcessHandle, DWORD *lpTargetHandle,
                                DWORD dwDesiredAccess, BOOL bInheritHandle, DWORD dwOptions)
{
    ProcessHandles *handles = process_handles();
    uint32_t copy = WIN32_HANDLE_NONE;

    (void) dwDesiredAccess;
    (void) bInheritHandle;

    if (!names_own_process(hSourceProcessHandle) || !names_own_process(hTargetProcessHandle)) {
        thread_set_last_error(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    if (hSourceHandle == K32_PSEUDO_PROCESS) {
        copy = handle_table_add(handles, Win32HandleProcess, process_current());
    } else if (hSourceHandle == K32_PSEUDO_THREAD) {
        Thread *thread = thread_current();

        copy = handle_table_add(handles, Win32HandleThread, thread);
        if (copy != WIN32_HANDLE_NONE) {
            thread->handle_refs++;
        }
    } else {
        copy = handle_table_duplicate(handles, hSourceHandle);
    }

    if (copy == WIN32_HANDLE_NONE) {
        thread_set_last_error(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (lpTargetHandle != NULL && !process_copy_out(lpTargetHandle, &copy, sizeof(copy))) {
        handle_table_close(handles, process_address_space(), copy);
        thread_set_last_error(ERROR_NOACCESS);
        return FALSE;
    }
    if ((dwOptions & DUPLICATE_CLOSE_SOURCE) != 0) {
        handle_table_close(handles, process_address_space(), hSourceHandle);
    }

    return TRUE;
}

/* The C runtime's handle table is as large as it asks, up to 256 (Q53GAME). */
UINT WINAPI k32_SetHandleCount(UINT uNumber)
{
    return uNumber < K32_HANDLE_COUNT_MAX ? uNumber : K32_HANDLE_COUNT_MAX;
}

UINT WINAPI k32_SetErrorMode(UINT uMode)
{
    return process_swap_error_mode(uMode);
}

DWORD WINAPI k32_SetUnhandledExceptionFilter(DWORD lpTopLevelExceptionFilter)
{
    return process_swap_exception_filter(lpTopLevelExceptionFilter);
}

/*
 * There is no debugger to hear it. Windows 95 leaves the last error alone
 * (Q53GAME dbgstr), and so does this.
 */
void WINAPI k32_OutputDebugStringA(const char *lpOutputString)
{
    (void) lpOutputString;
}

/*
 * Windows 95 ignores both arguments and plays the default sound, which a
 * machine without sound does not (PROVISIONAL: unmeasured).
 */
BOOL WINAPI k32_Beep(DWORD dwFreq, DWORD dwDuration)
{
    (void) dwFreq;
    (void) dwDuration;

    return TRUE;
}

/*
 * Q54PROC refused: a program that is not there is error 2, and no names at
 * all error 87. There is no disk to find one on here (ADR-110), so every
 * program is one that is not there.
 */
static BOOL no_program(bool named)
{
    thread_set_last_error(named ? ERROR_FILE_NOT_FOUND : ERROR_INVALID_PARAMETER);

    return FALSE;
}

BOOL WINAPI k32_CreateProcessA(const char *lpApplicationName, char *lpCommandLine,
                               void *lpProcessAttributes, void *lpThreadAttributes,
                               BOOL bInheritHandles, DWORD dwCreationFlags, void *lpEnvironment,
                               const char *lpCurrentDirectory, void *lpStartupInfo,
                               void *lpProcessInformation)
{
    (void) lpProcessAttributes;
    (void) lpThreadAttributes;
    (void) bInheritHandles;
    (void) dwCreationFlags;
    (void) lpEnvironment;
    (void) lpCurrentDirectory;
    (void) lpStartupInfo;
    (void) lpProcessInformation;

    return no_program(lpApplicationName != NULL || lpCommandLine != NULL);
}

BOOL WINAPI k32_CreateProcessW(const uint16_t *lpApplicationName, uint16_t *lpCommandLine,
                               void *lpProcessAttributes, void *lpThreadAttributes,
                               BOOL bInheritHandles, DWORD dwCreationFlags, void *lpEnvironment,
                               const uint16_t *lpCurrentDirectory, void *lpStartupInfo,
                               void *lpProcessInformation)
{
    (void) lpProcessAttributes;
    (void) lpThreadAttributes;
    (void) bInheritHandles;
    (void) dwCreationFlags;
    (void) lpEnvironment;
    (void) lpCurrentDirectory;
    (void) lpStartupInfo;
    (void) lpProcessInformation;

    return no_program(lpApplicationName != NULL || lpCommandLine != NULL);
}

/* The running process is the only one a handle here can name, and it is still running. */
BOOL WINAPI k32_GetExitCodeProcess(DWORD hProcess, DWORD *lpExitCode)
{
    DWORD code = STILL_ACTIVE;

    if (!names_own_process(hProcess)) {
        thread_set_last_error(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (!process_copy_out(lpExitCode, &code, sizeof(code))) {
        thread_set_last_error(ERROR_NOACCESS);
        return FALSE;
    }

    return TRUE;
}

/* Ending itself, the process ends as ExitProcess ends it (Q54PROC terminate's code). */
BOOL WINAPI k32_TerminateProcess(DWORD hProcess, UINT uExitCode)
{
    if (!names_own_process(hProcess)) {
        thread_set_last_error(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    process_exit(uExitCode);

    return TRUE;
}

/*
 * No thread is ever suspended here. Q54PROC resume_running: resuming one that
 * runs answers -1 and leaves the last error alone.
 */
DWORD WINAPI k32_ResumeThread(DWORD hThread)
{
    if (hThread != K32_PSEUDO_THREAD &&
        handle_table_find_thread(process_handles(), hThread) == NULL) {
        thread_set_last_error(ERROR_INVALID_HANDLE);
    }

    return 0xFFFFFFFFU;
}
