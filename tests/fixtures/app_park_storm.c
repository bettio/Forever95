/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * sched.park_storm's program (ADR-353). It parks, giving the controller back
 * control, APP_PARK_STORM_TURNS times in a row: under the stress the suite
 * runs it with, an interrupt then lands sooner or later wherever a park's
 * own step could be cut.
 */

#include "app_checks.h"

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);

/* The private call that parks the thread until the controller resumes it. */
#define CONTROLLER_YIELD 0xF004UL

void mainCRTStartup(void)
{
    unsigned long turn;

    for (turn = 0; turn < APP_PARK_STORM_TURNS; turn++) {
        unsigned long id = CONTROLLER_YIELD;

        __asm__ __volatile__("int $0x30" : "+a"(id) : : "ecx", "edx", "memory", "cc");
    }

    ExitProcess(APP_PARK_STORM_DONE);
}
