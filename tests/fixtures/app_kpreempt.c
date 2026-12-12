/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A thread in a long kernel call is switched away at its quantum's end, as
 * one in its own code is (ADR-352). Two threads spin in ring 3, each counting
 * a turn whenever it finds the other ran last; the primary thread makes one
 * copy long enough to span many ticks. Each spinner has to gain several
 * turns while the copy lasts. A kernel that never switched in the middle of
 * a call would give them at most one each, at the call's two ends.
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
__declspec(dllimport) unsigned long __stdcall GetTickCount(void);
__declspec(dllimport) void __stdcall RtlMoveMemory(void *Destination, const void *Source,
                                                   unsigned long Length);
__declspec(dllimport) void *__stdcall VirtualAlloc(void *lpAddress, unsigned long dwSize,
                                                   unsigned long flAllocationType,
                                                   unsigned long flProtect);

#define INFINITE 0xFFFFFFFFUL
#define MEM_COMMIT 0x1000UL
#define MEM_RESERVE 0x2000UL
#define PAGE_READWRITE 0x04UL

#define FIRST_SIZE 0x00040000UL
#define LAST_SIZE 0x04000000UL

static volatile unsigned long last;
static volatile unsigned long turns[3];
static volatile unsigned long started[3];
static volatile unsigned long stop;

static unsigned long __stdcall spinner(void *argument)
{
    unsigned long me = (unsigned long) argument;

    started[me] = 1;
    while (!stop) {
        if (last != me) {
            last = me;
            turns[me]++;
        }
    }

    return 0;
}

void mainCRTStartup(void)
{
    unsigned long bits = 0;
    unsigned long size = FIRST_SIZE;
    unsigned long before;
    unsigned long spent;
    unsigned long first_turns;
    unsigned long second_turns;
    char *source = (char *) VirtualAlloc(0, LAST_SIZE, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    char *destination =
        (char *) VirtualAlloc(0, LAST_SIZE, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    void *first = CreateThread(0, 0, spinner, (void *) 1, 0, 0);
    void *second = CreateThread(0, 0, spinner, (void *) 2, 0, 0);

    if (source == 0 || destination == 0 || first == 0 || second == 0) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }

    while (!started[1] || !started[2]) {
        last = 0;
    }

    for (;;) {
        before = GetTickCount();
        RtlMoveMemory(destination, source, size);
        spent = (GetTickCount() - before) / 10;
        if (spent >= APP_KPREEMPT_CALL_TICKS || size == LAST_SIZE) {
            break;
        }
        size *= 2;
    }

    first_turns = turns[1];
    second_turns = turns[2];
    before = GetTickCount();
    RtlMoveMemory(destination, source, size);
    spent = (GetTickCount() - before) / 10;
    first_turns = turns[1] - first_turns;
    second_turns = turns[2] - second_turns;

    stop = 1;
    WaitForSingleObject(first, INFINITE);
    WaitForSingleObject(second, INFINITE);

    /* Half the ticks aimed at: the copy measured may run faster than the one calibrated. */
    if (spent >= APP_KPREEMPT_CALL_TICKS / 2) {
        bits |= APP_KPREEMPT_CALL_LONG;
    }
    if (first_turns >= APP_KPREEMPT_TURNS && second_turns >= APP_KPREEMPT_TURNS) {
        bits |= APP_KPREEMPT_TURNS_TAKEN;
    }

    ExitProcess(APP_CHECKS_STATUS(bits));
}
