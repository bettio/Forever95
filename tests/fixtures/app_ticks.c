/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The TG17 timer program. It reads the kernel's tick count, then spins in
 * ring 3 and reads it again between spins until it has moved on by
 * APP_TICKS_WANTED. Nothing but the timer moves it, so a program that never
 * gets there hangs and its test runs out of time. It also checks that the
 * count never goes backwards.
 */

#include "app_checks.h"

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);

#define TICKS 0xF007UL

/* Enough work between two reads that most of the time is spent in the program. */
#define SPIN 10000UL

static unsigned long ticks(void)
{
    unsigned long value = TICKS;

    __asm__ __volatile__("int $0x30" : "+a"(value) : : "ecx", "edx", "memory", "cc");

    return value;
}

void mainCRTStartup(void)
{
    unsigned long bits = APP_TICKS_MONOTONIC;
    unsigned long first = ticks();
    unsigned long last = first;
    volatile unsigned long spin;

    while (last - first < APP_TICKS_WANTED) {
        unsigned long now;

        for (spin = 0; spin < SPIN; spin++) {
        }

        now = ticks();
        if (now < last) {
            bits &= ~APP_TICKS_MONOTONIC;
        }
        last = now;
    }

    bits |= APP_TICKS_ADVANCED;

    ExitProcess(APP_CHECKS_STATUS(bits));
}
