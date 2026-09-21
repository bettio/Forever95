/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The M18 program. It imports from two DLLs, one of which imports from the
 * other, by name, by ordinal and as data, and checks from the inside that each
 * import reached the code or data it names. The verdict is its exit status
 * (ADR-029).
 */

#include "app_checks.h"

__declspec(dllimport) unsigned long __stdcall GetVersion(void);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);

unsigned long __stdcall LibAAdd(unsigned long a, unsigned long b);
unsigned long __stdcall LibAPeek(void);
unsigned long __stdcall LibASecret(void);
__declspec(dllimport) extern volatile unsigned long LibAValue;

unsigned long __stdcall LibBTwice(unsigned long value);
unsigned long __stdcall LibBVersion(void);

static unsigned long checks;

static int stack_balanced = 1;

static unsigned long before_call;

static unsigned long stack_pointer(void)
{
    unsigned long esp;
    __asm__ __volatile__("movl %%esp, %0" : "=r"(esp));
    return esp;
}

#define CALL(expression)                                                                           \
    (before_call = stack_pointer(), (expression));                                                 \
    stack_balanced = stack_balanced && before_call == stack_pointer()

void mainCRTStartup(void)
{
    /* 20 doubled by LIBB, reached through LIBA, plus 2. */
    unsigned long sum = CALL(LibAAdd(20, 2));

    if (sum == 42) {
        checks |= APP_DLL_CALL;
    }

    unsigned long secret = CALL(LibASecret());

    if (secret == 0x005EC2E7UL) {
        checks |= APP_DLL_ORDINAL;
    }

    if (LibAValue == 0x0A11A7A5UL) {
        checks |= APP_DLL_DATA;
    }

    /* The same variable, not a copy: a write here is what the DLL reads. */
    LibAValue = 0xFEEDFACEUL;
    unsigned long seen = CALL(LibAPeek());

    if (seen == 0xFEEDFACEUL) {
        checks |= APP_DLL_SHARED_DATA;
    }

    unsigned long twice = CALL(LibBTwice(21));
    unsigned long version = CALL(LibBVersion());
    unsigned long expected = CALL(GetVersion());

    if (twice == 42 && version == expected) {
        checks |= APP_DLL_DEPENDENCY;
    }

    if (stack_balanced) {
        checks |= APP_DLL_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
