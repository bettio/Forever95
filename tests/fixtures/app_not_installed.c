/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Our DLLs for what is not installed (ADR-855): each call's answer, what it
 * takes off the stack, that it writes nothing, and its ordinal. It reports
 * through its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) unsigned long __stdcall ImmAssociateContext(void *hWnd, unsigned long hIMC);
__declspec(dllimport) unsigned long __stdcall ImmGetContext(void *hWnd);
__declspec(dllimport) void *__stdcall ImmGetDefaultIMEWnd(void *hWnd);
__declspec(dllimport) int __stdcall ImmGetOpenStatus(unsigned long hIMC);
__declspec(dllimport) int __stdcall ImmNotifyIME(unsigned long hIMC, unsigned long dwAction,
                                                 unsigned long dwIndex, unsigned long dwValue);
__declspec(dllimport) int __stdcall ImmReleaseContext(void *hWnd, unsigned long hIMC);
__declspec(dllimport) int __stdcall ImmSetOpenStatus(unsigned long hIMC, int fOpen);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) void *__stdcall GetProcAddress(void *hModule, const char *lpProcName);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);

#define UNTOUCHED 0xDEADUL

static unsigned long before_call;
static unsigned long last_answer;
static int stack_balanced = 1;

/* The call's answer, with the stack held to where it was. */
static unsigned long answered(unsigned long answer, unsigned long stack)
{
    stack_balanced = stack_balanced && before_call == stack;
    return answer;
}

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), last_answer = (unsigned long) (expression),                \
     answered(last_answer, app_stack_pointer()))

/* Whether @p library has @p function at @p ordinal. */
static int at(const char *library, unsigned long ordinal, void *function)
{
    return GetProcAddress(GetModuleHandleA(library), (const char *) ordinal) == function;
}

/* No input method: 0 for everything, and the last error as it was. */
static int input_method(void)
{
    unsigned long answers = 0;

    SetLastError(UNTOUCHED);
    answers |= CALL(ImmGetContext(0));
    answers |= CALL(ImmSetOpenStatus(0, 0));
    answers |= CALL(ImmGetOpenStatus(0));
    answers |= CALL(ImmNotifyIME(0, 0x15, 4, 0));
    answers |= CALL(ImmAssociateContext(0, 0));
    answers |= CALL(ImmReleaseContext(0, 0));
    answers |= CALL(ImmGetDefaultIMEWnd(0));
    return answers == 0 && GetLastError() == UNTOUCHED && at("IMM32.DLL", 1, ImmAssociateContext) &&
           at("IMM32.DLL", 25, ImmGetContext) && at("IMM32.DLL", 29, ImmGetDefaultIMEWnd) &&
           at("IMM32.DLL", 40, ImmGetOpenStatus) && at("IMM32.DLL", 53, ImmNotifyIME) &&
           at("IMM32.DLL", 57, ImmReleaseContext) && at("IMM32.DLL", 66, ImmSetOpenStatus);
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;

    if (input_method()) {
        checks |= APP_NOT_INSTALLED_INPUT_METHOD;
    }
    if (stack_balanced) {
        checks |= APP_NOT_INSTALLED_STACK_BALANCE;
    }
    ExitProcess(APP_CHECKS_STATUS(checks));
}
