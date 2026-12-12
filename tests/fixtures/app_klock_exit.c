/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A process ends while one of its threads waits for the kernel lock, behind
 * a thread of another process (ADR-350). Built twice. The holder's primary
 * thread is switched away inside the kernel twice by the kernel probe: the
 * waiter's thread runs first and finds the lock held, then the holder's own
 * worker does; the holder's process is then stopped. Its worker never gets
 * the lock; the waiter does, and ends as it should.
 */

#include "app_checks.h"

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
#ifdef KLOCK_HOLDER
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                   unsigned long dwStackSize,
                                                   unsigned long(__stdcall *lpStartAddress)(void *),
                                                   void *lpParameter, unsigned long dwCreationFlags,
                                                   unsigned long *lpThreadId);
#endif

#define KERNEL_PROBE 0xF050UL
#define PROBE_PLAIN 0UL
#define PROBE_STOP 3UL
#define PROBE_HELD 0x1UL

static unsigned long probe(unsigned long turns, unsigned long mode)
{
    unsigned long answer = KERNEL_PROBE;
    unsigned long start = turns;
    unsigned long end = mode;

    __asm__ __volatile__("int $0x30" : "+a"(answer), "+c"(start), "+d"(end) : : "memory", "cc");

    return answer;
}

#ifdef KLOCK_HOLDER
static unsigned long __stdcall worker(void *argument)
{
    (void) argument;

    probe(0, PROBE_PLAIN);

    return 0;
}

void mainCRTStartup(void)
{
    if (CreateThread(0, 0, worker, 0, 0, 0) == 0) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }

    /* Never returns: the process is stopped once both threads wait. */
    probe(2, PROBE_STOP);

    ExitProcess(APP_CHECKS_STATUS(0));
}
#else
void mainCRTStartup(void)
{
    unsigned long bits = 0;

    if ((probe(0, PROBE_PLAIN) & PROBE_HELD) != 0) {
        bits |= APP_KLOCK_EXIT_SERVED;
    }

    ExitProcess(APP_CHECKS_STATUS(bits));
}
#endif
