/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * InterlockedIncrement and InterlockedExchange are one step against the
 * program's own instructions on the same value (ADR-353), with every quantum
 * cut to a fraction of a tick by the suite. One thread increments a word by
 * the call while its sibling increments it with LOCK INC: no increment of
 * either may be lost. Then three tokens go round between a word, a thread
 * exchanging by the call and one exchanging with XCHG: none may be lost or
 * doubled.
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
__declspec(dllimport) long __stdcall InterlockedIncrement(long *lpAddend);
__declspec(dllimport) long __stdcall InterlockedExchange(long *Target, long Value);

#define INFINITE 0xFFFFFFFFUL

/* Many, for each takes a few instructions and has to be met by the end of a quantum. */
#define INCREMENTS 2000000UL
#define EXCHANGES 2000000UL

/* The tokens 1, 2 and 4: their sum is the only one any two or three of them make. */
#define TOKENS 7L

static long counted;
static volatile unsigned long calls_done;
static volatile unsigned long own_increments;

static long slot = 1;
static volatile long own_token = 2;
static volatile unsigned long own_exchanges;

static unsigned long __stdcall own_incrementer(void *argument)
{
    (void) argument;

    while (!calls_done) {
        __asm__ __volatile__("lock incl %0" : "+m"(counted) : : "memory", "cc");
        own_increments++;
    }

    return 0;
}

static unsigned long __stdcall own_exchanger(void *argument)
{
    long token = own_token;

    (void) argument;

    while (!calls_done) {
        __asm__ __volatile__("xchgl %0, %1" : "+r"(token), "+m"(slot) : : "memory");
        own_exchanges++;
    }
    own_token = token;

    return 0;
}

void mainCRTStartup(void)
{
    unsigned long bits = 0;
    unsigned long i;
    long token = 4;
    void *sibling = CreateThread(0, 0, own_incrementer, 0, 0, 0);

    for (i = 0; sibling != 0 && i < INCREMENTS; i++) {
        InterlockedIncrement(&counted);
    }
    calls_done = 1;
    if (sibling != 0) {
        WaitForSingleObject(sibling, INFINITE);
    }
    if (sibling != 0 && own_increments != 0 &&
        (unsigned long) counted == INCREMENTS + own_increments) {
        bits |= APP_INTERLOCKED_INCREMENTS;
    }

    calls_done = 0;
    sibling = CreateThread(0, 0, own_exchanger, 0, 0, 0);
    for (i = 0; sibling != 0 && i < EXCHANGES; i++) {
        token = InterlockedExchange(&slot, token);
    }
    calls_done = 1;
    if (sibling != 0) {
        WaitForSingleObject(sibling, INFINITE);
    }
    if (sibling != 0 && own_exchanges != 0 && slot + token + own_token == TOKENS &&
        slot != token && token != own_token && slot != own_token) {
        bits |= APP_INTERLOCKED_TOKENS;
    }

    ExitProcess(APP_CHECKS_STATUS(bits));
}
