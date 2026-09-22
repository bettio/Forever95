/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The TG17 blocking program. The test controller starts a worker at the
 * exported SchedWorker with the worker's own TID as its argument, which the
 * worker publishes. The primary thread waits for it to return through the
 * private wait call, and the worker yields APP_WAIT_ROUNDS times, checking
 * after each that the primary is still inside its wait. The primary then
 * checks that the wait gave exactly what the worker returned, and that a
 * second wait for the ended worker gives the same at once.
 *
 * Both check the refusals: the primary waits for TID 0 and for one no thread
 * has, the worker for itself.
 *
 * Built with EXIT_WHILE_BLOCKED, the worker calls ExitProcess instead of
 * returning, with the primary still blocked.
 */

#include "app_checks.h"

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);

#define YIELD 0xF005UL
#define WAIT_THREAD 0xF008UL

/* No thread of a boot gets a TID this high. */
#define UNKNOWN_TID 0x7FFFFFFFUL

#define PRIMARY_STARTED 0UL
#define PRIMARY_WAITING 1UL
#define PRIMARY_BACK 2UL

static volatile unsigned long worker_tid;
static volatile unsigned long worker_status;
static volatile unsigned long primary_state;

static void yield(void)
{
    unsigned long id = YIELD;

    __asm__ __volatile__("int $0x30" : "+a"(id) : : "ecx", "edx", "memory", "cc");
}

static unsigned long wait_thread(unsigned long tid)
{
    unsigned long result = WAIT_THREAD;

    __asm__ __volatile__("int $0x30" : "+a"(result), "+c"(tid) : : "edx", "memory", "cc");

    return result;
}

unsigned long __stdcall SchedWorker(void *argument)
{
    unsigned long bits = APP_WAIT_HELD;
    unsigned long round;

    if (wait_thread((unsigned long) argument) == APP_WAIT_FAILED) {
        bits |= APP_WAIT_REFUSED;
    }

    worker_tid = (unsigned long) argument;

    /* Only once the primary is in its wait does holding it mean anything. */
    while (primary_state == PRIMARY_STARTED) {
        yield();
    }

    for (round = 0; round < APP_WAIT_ROUNDS; round++) {
        yield();
        if (primary_state != PRIMARY_WAITING) {
            bits &= ~APP_WAIT_HELD;
        }
    }

    worker_status = APP_CHECKS_STATUS(bits);

#ifdef EXIT_WHILE_BLOCKED
    ExitProcess(worker_status);
#endif

    return worker_status;
}

void mainCRTStartup(void)
{
    unsigned long bits = 0;
    unsigned long result;

    if (wait_thread(0) == APP_WAIT_FAILED && wait_thread(UNKNOWN_TID) == APP_WAIT_FAILED) {
        bits |= APP_WAIT_REFUSED;
    }

    while (worker_tid == 0) {
        yield();
    }

    primary_state = PRIMARY_WAITING;
    result = wait_thread(worker_tid);
    primary_state = PRIMARY_BACK;

    if (result == worker_status && APP_CHECKS_HAS_SIGNATURE(result)) {
        bits |= APP_WAIT_RESULT;
    }

    if (wait_thread(worker_tid) == result) {
        bits |= APP_WAIT_ENDED;
    }

    ExitProcess(APP_CHECKS_STATUS(bits));
}
