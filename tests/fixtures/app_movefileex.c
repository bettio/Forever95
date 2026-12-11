/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The MoveFileExA program: Windows 95's MoveFileExA is not implemented: it
 * answers ERROR_CALL_NOT_IMPLEMENTED before it looks at a file, NULL names
 * included; installers fall back on WININIT.INI. It reports what it found in
 * its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) int __stdcall MoveFileExA(const char *lpExistingFileName,
                                                const char *lpNewFileName, unsigned long dwFlags);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);

#define ERROR_CALL_NOT_IMPLEMENTED 120UL
#define ERROR_NOACCESS 998UL
#define UNTOUCHED_ERROR 0x20005A5AUL

static unsigned long before_call;
static int stack_balanced = 1;

/* One call: FALSE, and the error it leaves. */
static int refused_with(const char *from, const char *to, unsigned long flags,
                        unsigned long error)
{
    int ok;

    SetLastError(UNTOUCHED_ERROR);
    before_call = app_stack_pointer();
    ok = MoveFileExA(from, to, flags);
    stack_balanced = stack_balanced && before_call == app_stack_pointer();

    return ok == 0 && GetLastError() == error;
}

void mainCRTStartup(void)
{
    static const unsigned long flags[] = {0, 1, 2, 3, 4, 5, 8, 0x10, 0x30};
    unsigned long checks = 0;
    int right = 1;

    for (unsigned long i = 0; i < sizeof(flags) / sizeof(flags[0]); i++) {
        right = right && refused_with("C:\\x.txt", "C:\\y.txt", flags[i],
                                      ERROR_CALL_NOT_IMPLEMENTED);
    }
    if (right) {
        checks |= APP_MOVEFILEEX_FLAGS;
    }
    if (refused_with(0, "C:\\y.txt", 1, ERROR_CALL_NOT_IMPLEMENTED) &&
        refused_with("C:\\x.txt", 0, 4, ERROR_CALL_NOT_IMPLEMENTED) &&
        refused_with(0, 0, 0, ERROR_CALL_NOT_IMPLEMENTED)) {
        checks |= APP_MOVEFILEEX_NULLS;
    }
    if (refused_with((const char *) 0x10, "C:\\y.txt", 0, ERROR_NOACCESS) &&
        refused_with("C:\\x.txt", (const char *) 0x10, 0, ERROR_NOACCESS)) {
        checks |= APP_MOVEFILEEX_UNREADABLE;
    }
    if (stack_balanced) {
        checks |= APP_MOVEFILEEX_STACK_BALANCE;
    }

    SetLastError(0);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
