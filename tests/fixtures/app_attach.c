/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The M18 attach program. By the time it runs, both DLLs it imports have
 * attached, dependency first, and it checks that from what they recorded. It
 * then starts a line and exits, and the DLLs finish that line as they detach.
 * The verdict is its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

unsigned long __stdcall LibCImageBase(void);
__declspec(dllimport) extern volatile unsigned long LibCInstance;

unsigned long __stdcall LibDImageBase(void);
__declspec(dllimport) extern volatile unsigned long LibDSequence[8];
__declspec(dllimport) extern volatile unsigned long LibDSequenceLen;
__declspec(dllimport) extern volatile unsigned long LibDInstance;

static unsigned long checks;

static int stack_balanced = 1;

static unsigned long before_call;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static int is_upper(unsigned long tag)
{
    return tag >= 'A' && tag <= 'Z';
}

void mainCRTStartup(void)
{
    unsigned long len = LibDSequenceLen;
    unsigned long first = LibDSequence[0];
    unsigned long second = LibDSequence[1];

    if (len == 2) {
        checks |= APP_ATTACH_ONCE;
    }

    if ((first | 0x20) == 'd' && (second | 0x20) == 'c') {
        checks |= APP_ATTACH_ORDER;
    }

    if (len == 2 && is_upper(first) && is_upper(second)) {
        checks |= APP_ATTACH_RESERVED;
    }

    unsigned long c_base = CALL(LibCImageBase());
    unsigned long d_base = CALL(LibDImageBase());

    if (LibCInstance == c_base && LibDInstance == d_base && c_base != d_base) {
        checks |= APP_ATTACH_INSTANCE;
    }

    void *out = CALL(GetStdHandle(STD_OUTPUT_HANDLE));
    unsigned long written = 0;
    int ok = CALL(WriteFile(out, "DETACH=", 7, &written, 0));

    if (stack_balanced && ok && written == 7) {
        checks |= APP_ATTACH_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
