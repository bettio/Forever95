/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The stub program: every name Windows 95 exports only as a failing stub,
 * called once with arguments it never looks at. Each must answer as Windows
 * 95's does (0, or -1 for FindFirstFileW), leave ERROR_CALL_NOT_IMPLEMENTED,
 * and remove exactly its arguments. It reports what it found in its exit
 * status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

#define W 1UL

__declspec(dllimport) unsigned long __stdcall GetModuleFileNameW(unsigned long, unsigned long,
                                                                 unsigned long);
__declspec(dllimport) unsigned long __stdcall FindNextFileW(unsigned long, unsigned long);
__declspec(dllimport) unsigned long __stdcall FindFirstFileW(unsigned long, unsigned long);
__declspec(dllimport) unsigned long __stdcall FreeEnvironmentStringsW(unsigned long);
__declspec(dllimport) unsigned long __stdcall GetEnvironmentStringsW(void);
__declspec(dllimport) unsigned long __stdcall GetStringTypeW(unsigned long, unsigned long,
                                                             unsigned long, unsigned long);
__declspec(dllimport) unsigned long __stdcall LCMapStringW(unsigned long, unsigned long,
                                                           unsigned long, unsigned long,
                                                           unsigned long, unsigned long);
__declspec(dllimport) unsigned long __stdcall SetEnvironmentVariableW(unsigned long,
                                                                      unsigned long);
__declspec(dllimport) unsigned long __stdcall GetLocaleInfoW(unsigned long, unsigned long,
                                                             unsigned long, unsigned long);
__declspec(dllimport) unsigned long __stdcall CompareStringW(unsigned long, unsigned long,
                                                             unsigned long, unsigned long,
                                                             unsigned long, unsigned long);
__declspec(dllimport) unsigned long __stdcall GetCurrentDirectoryW(unsigned long, unsigned long);
__declspec(dllimport) unsigned long __stdcall SetCurrentDirectoryW(unsigned long);
__declspec(dllimport) unsigned long __stdcall SetFileAttributesW(unsigned long, unsigned long);
__declspec(dllimport) unsigned long __stdcall GetFullPathNameW(unsigned long, unsigned long,
                                                               unsigned long, unsigned long);
__declspec(dllimport) unsigned long __stdcall CreateDirectoryW(unsigned long, unsigned long);
__declspec(dllimport) unsigned long __stdcall DeleteFileW(unsigned long);
__declspec(dllimport) unsigned long __stdcall MoveFileW(unsigned long, unsigned long);
__declspec(dllimport) unsigned long __stdcall RemoveDirectoryW(unsigned long);
__declspec(dllimport) unsigned long __stdcall GetDriveTypeW(unsigned long);
__declspec(dllimport) unsigned long __stdcall HeapUnlock(unsigned long);
__declspec(dllimport) unsigned long __stdcall HeapWalk(unsigned long, unsigned long);
__declspec(dllimport) unsigned long __stdcall HeapLock(unsigned long);
__declspec(dllimport) unsigned long __stdcall HeapCompact(unsigned long, unsigned long);
__declspec(dllimport) unsigned long __stdcall CreateFileW(unsigned long, unsigned long,
                                                          unsigned long, unsigned long,
                                                          unsigned long, unsigned long,
                                                          unsigned long);
__declspec(dllimport) unsigned long __stdcall GetTempPathW(unsigned long, unsigned long);
__declspec(dllimport) unsigned long __stdcall CopyFileW(unsigned long, unsigned long,
                                                        unsigned long);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) unsigned long __stdcall GetProcessHeaps(unsigned long, unsigned long);
__declspec(dllimport) unsigned long __stdcall GetProcessWorkingSetSize(unsigned long, unsigned long,
                                                                       unsigned long);
__declspec(dllimport) unsigned long __stdcall SetProcessWorkingSetSize(unsigned long, unsigned long,
                                                                       unsigned long);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);

#define ERROR_CALL_NOT_IMPLEMENTED 120UL
#define UNTOUCHED_ERROR 0x20005A5AUL

static unsigned long before_call;
static int stack_balanced = 1;
static int answers_right = 1;
static int errors_right = 1;

/* Every call answers 0 but one; each must set the error and balance the stack. */
#define STUB(expected, expression)                                                                 \
    do {                                                                                           \
        unsigned long answer;                                                                      \
        SetLastError(UNTOUCHED_ERROR);                                                             \
        before_call = app_stack_pointer();                                                         \
        answer = (expression);                                                                     \
        stack_balanced = stack_balanced && before_call == app_stack_pointer();                     \
        answers_right = answers_right && answer == (expected);                                     \
        errors_right = errors_right && GetLastError() == ERROR_CALL_NOT_IMPLEMENTED;               \
    } while (0)

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    unsigned long invalid;

    STUB(0, GetModuleFileNameW(W, W, W));
    STUB(0, FindNextFileW(W, W));
    STUB(0, FreeEnvironmentStringsW(W));
    STUB(0, GetEnvironmentStringsW());
    STUB(0, GetStringTypeW(W, W, W, W));
    STUB(0, LCMapStringW(W, W, W, W, W, W));
    STUB(0, SetEnvironmentVariableW(W, W));
    STUB(0, GetLocaleInfoW(W, W, W, W));
    STUB(0, CompareStringW(W, W, W, W, W, W));
    STUB(0, GetCurrentDirectoryW(W, W));
    STUB(0, SetCurrentDirectoryW(W));
    STUB(0, SetFileAttributesW(W, W));
    STUB(0, GetFullPathNameW(W, W, W, W));
    STUB(0, CreateDirectoryW(W, W));
    STUB(0, DeleteFileW(W));
    STUB(0, MoveFileW(W, W));
    STUB(0, RemoveDirectoryW(W));
    STUB(0, GetDriveTypeW(W));
    STUB(0, HeapUnlock(W));
    STUB(0, HeapWalk(W, W));
    STUB(0, HeapLock(W));
    STUB(0, HeapCompact(W, W));
    STUB(0, CreateFileW(W, W, W, W, W, W, W));
    STUB(0, GetTempPathW(W, W));
    STUB(0, CopyFileW(W, W, W));
    STUB(0, GetProcessHeaps(W, W));
    STUB(0, GetProcessWorkingSetSize(W, W, W));
    STUB(0, SetProcessWorkingSetSize(W, W, W));
    if (answers_right) {
        checks |= APP_W95STUBS_ANSWERS;
    }

    /* The one stub whose nibble says -1: it must not answer NULL like CreateFileW. */
    answers_right = 1;
    STUB(0xFFFFFFFFUL, invalid = FindFirstFileW(W, W));
    if (answers_right && invalid == 0xFFFFFFFFUL) {
        checks |= APP_W95STUBS_INVALID;
    }
    if (errors_right) {
        checks |= APP_W95STUBS_ERRORS;
    }
    if (stack_balanced) {
        checks |= APP_W95STUBS_STACK_BALANCE;
    }

    SetLastError(0);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
