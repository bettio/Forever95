/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The TG14 program. Only the program itself can see the ring it runs in: its
 * code and stack selectors carry it in their low two bits, and its flags say
 * whether it could turn interrupts off or reach a port. It checks those, then
 * that its thread block is still where FS says with what Win32 promises in
 * it, and that the KERNEL32 image can be read, and reports what it found in
 * its exit status (ADR-029, ADR-058).
 */

#include "app_checks.h"

__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);

#define EFLAGS_IF 0x0200UL
#define EFLAGS_IOPL 0x3000UL

/* A code no entry point sets, so reading it back can only mean it was stored. */
#define PROGRAM_ERROR 0x20005678UL

#define KERNEL32_BASE ((const volatile unsigned char *) 0xBFF70000)

static unsigned long selector_cs(void)
{
    unsigned long value;

    __asm__ __volatile__("movl %%cs, %0" : "=r"(value));

    return value & 0xFFFF;
}

static unsigned long selector_ss(void)
{
    unsigned long value;

    __asm__ __volatile__("movl %%ss, %0" : "=r"(value));

    return value & 0xFFFF;
}

static unsigned long selector_ds(void)
{
    unsigned long value;

    __asm__ __volatile__("movl %%ds, %0" : "=r"(value));

    return value & 0xFFFF;
}

static unsigned long selector_es(void)
{
    unsigned long value;

    __asm__ __volatile__("movl %%es, %0" : "=r"(value));

    return value & 0xFFFF;
}

static unsigned long flags(void)
{
    unsigned long value;

    __asm__ __volatile__("pushfl\n\tpopl %0" : "=r"(value));

    return value;
}

static unsigned long stack_pointer(void)
{
    unsigned long value;

    __asm__ __volatile__("movl %%esp, %0" : "=r"(value));

    return value;
}

static unsigned long thread_block(unsigned long offset)
{
    unsigned long value;

    __asm__ __volatile__("movl %%fs:(%1), %0" : "=r"(value) : "r"(offset));

    return value;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    unsigned long esp = stack_pointer();

    if ((selector_cs() & 3) == 3) {
        checks |= APP_RING3_CODE;
    }
    if ((selector_ss() & 3) == 3) {
        checks |= APP_RING3_STACK;
    }
    if ((selector_ds() & 3) == 3 && (selector_es() & 3) == 3) {
        checks |= APP_RING3_DATA;
    }
    if ((flags() & EFLAGS_IOPL) == 0 && (flags() & EFLAGS_IF) != 0) {
        checks |= APP_RING3_FLAGS;
    }
    /*
     * KERNEL32's base frame heads the chain, as on Windows 95: on this
     * thread's stack, ending the chain, its handler in KERNEL32.
     */
    if (thread_block(0x08) <= thread_block(0x00) && thread_block(0x00) <= thread_block(0x04) - 8 &&
        *(const unsigned long *) thread_block(0x00) == 0xFFFFFFFFUL &&
        ((const unsigned long *) thread_block(0x00))[1] >= 0xBFF70000UL &&
        ((const unsigned long *) thread_block(0x00))[1] < 0xBFF80000UL) {
        checks |= APP_RING3_SEH_HEAD;
    }
    if (thread_block(0x08) <= esp && esp < thread_block(0x04)) {
        checks |= APP_RING3_STACK_BOUNDS;
    }

    SetLastError(PROGRAM_ERROR);

    if (GetLastError() == PROGRAM_ERROR && thread_block(0x0C) == PROGRAM_ERROR) {
        checks |= APP_RING3_LAST_ERROR;
    }
    if (KERNEL32_BASE[0] == 'M' && KERNEL32_BASE[1] == 'Z') {
        checks |= APP_RING3_KERNEL32_READABLE;
    }

    SetLastError(0);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
