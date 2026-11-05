/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The MulDiv program: a rounded half, a negative one, a zero divisor and an
 * overflow, answered as Windows 95 answered them in Q42SYS, through KERNEL32's
 * export, which must remove its three arguments and leave the last error
 * alone. It reports what it found in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) int __stdcall MulDiv(int nNumber, int nNumerator, int nDenominator);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);

#define UNTOUCHED_ERROR 0x20005A5AUL

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    int answer[4];

    SetLastError(UNTOUCHED_ERROR);
    CALL(answer[0] = MulDiv(5, 3, 2));
    CALL(answer[1] = MulDiv(-5, 3, 2));
    CALL(answer[2] = MulDiv(1, 1, 0));
    CALL(answer[3] = MulDiv(2147483647, 2, 1));
    if (answer[0] == 8 && answer[1] == -8) {
        checks |= APP_MULDIV_ROUNDED;
    }
    if (answer[2] == -1 && answer[3] == -1) {
        checks |= APP_MULDIV_REFUSED;
    }
    if (GetLastError() == UNTOUCHED_ERROR) {
        checks |= APP_MULDIV_LAST_ERROR;
    }
    if (stack_balanced) {
        checks |= APP_MULDIV_STACK_BALANCE;
    }
    SetLastError(0);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
