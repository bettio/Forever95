/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A thread switched away inside the kernel, holding the kernel lock, as an
 * interrupt will switch it once its quantum is over (ADR-352). The kernel
 * probe makes the switches by hand: the primary thread is switched away three
 * times in one call, its sibling spinning in ring 3 meanwhile, then three
 * times again with the kernel's own space loaded, and three times inside a
 * section no switch may cut. Its x87 state, the lock and the space it had
 * have to come back each time.
 */

#include "app_checks.h"

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                   unsigned long dwStackSize,
                                                   unsigned long(__stdcall *lpStartAddress)(void *),
                                                   void *lpParameter, unsigned long dwCreationFlags,
                                                   unsigned long *lpThreadId);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);

#define INFINITE 0xFFFFFFFFUL

#define KERNEL_PROBE 0xF050UL
#define PROBE_PLAIN 0UL
#define PROBE_FOREIGN_SPACE 1UL
#define PROBE_NO_SWITCH 2UL
#define PROBE_HELD 0x1UL
#define PROBE_SPACE_KEPT 0x2UL
#define PROBE_SWITCHED 0x4UL

static volatile unsigned long spins;
static volatile unsigned long spinning;
static volatile unsigned long stop;

static unsigned long __stdcall spinner(void *argument)
{
    (void) argument;

    spinning = 1;
    while (!stop) {
        spins++;
    }

    return 0;
}

static unsigned long probe(unsigned long turns, unsigned long mode)
{
    unsigned long answer = KERNEL_PROBE;
    unsigned long start = turns;
    unsigned long end = mode;

    __asm__ __volatile__("int $0x30" : "+a"(answer), "+c"(start), "+d"(end) : : "memory", "cc");

    return answer;
}

/* The probe's switches kept the lock, the space and switched; each a sibling's turn. */
static int probe_switched(unsigned long mode)
{
    unsigned long before = spins;
    unsigned long answer = probe(APP_KSWITCH_TURNS, mode);

    return (answer & (PROBE_HELD | PROBE_SPACE_KEPT | PROBE_SWITCHED)) ==
               (PROBE_HELD | PROBE_SPACE_KEPT | PROBE_SWITCHED) &&
           spins != before;
}

void mainCRTStartup(void)
{
    unsigned long bits = 0;
    unsigned short control = APP_KSWITCH_CONTROL;
    unsigned short control_after = 0;
    double one = 0.0;
    unsigned long answer;
    void *worker = CreateThread(0, 0, spinner, 0, 0, 0);

    if (worker == 0) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }

    /* The sibling is queued once it has run: the tick takes the CPU from here to it. */
    while (!spinning) {
    }

    __asm__ __volatile__("fldcw %0\n\tfld1" : : "m"(control));

    if (probe_switched(PROBE_PLAIN)) {
        bits |= APP_KSWITCH_SIBLING_RAN;
    }
    if (probe_switched(PROBE_FOREIGN_SPACE)) {
        bits |= APP_KSWITCH_SPACE;
    }

    __asm__ __volatile__("fnstcw %0\n\tfstpl %1" : "=m"(control_after), "=m"(one));
    if (control_after == APP_KSWITCH_CONTROL && one == 1.0) {
        bits |= APP_KSWITCH_X87;
    }

    answer = probe(APP_KSWITCH_TURNS, PROBE_NO_SWITCH);
    if ((answer & PROBE_HELD) != 0 && (answer & PROBE_SWITCHED) == 0) {
        bits |= APP_KSWITCH_UNCUT;
    }

    stop = 1;
    WaitForSingleObject(worker, INFINITE);

    ExitProcess(APP_CHECKS_STATUS(bits));
}
