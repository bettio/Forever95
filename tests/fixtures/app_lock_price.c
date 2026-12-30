/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * What a program pays for a critical section that nobody else wants, in
 * instructions of the processor's. On a guest's own time (GUEST_TIME) each
 * takes a nanosecond, so the performance counter counts them, and a busy host
 * makes no difference. A call of the kernel is 760 of them, two for each lock.
 */

#include "app_support.h"

typedef struct
{
    unsigned long low;
    unsigned long high;
} LARGE_INTEGER;

typedef struct
{
    void *DebugInfo;
    long LockCount;
    long RecursionCount;
    unsigned long OwningThread;
    void *LockSemaphore;
    unsigned long SpinCount;
} CRITICAL_SECTION;

__declspec(dllimport) void __stdcall EnterCriticalSection(CRITICAL_SECTION *lpCriticalSection);
__declspec(dllimport) void __stdcall InitializeCriticalSection(CRITICAL_SECTION *lpCriticalSection);
__declspec(dllimport) void __stdcall LeaveCriticalSection(CRITICAL_SECTION *lpCriticalSection);
__declspec(dllimport) int __stdcall QueryPerformanceCounter(LARGE_INTEGER *count);
__declspec(dllimport) int __stdcall QueryPerformanceFrequency(LARGE_INTEGER *frequency);

#define PAIRS 100000UL
/* It takes 45, the loop here among them; this is a third over that. */
#define PRICE_MOST 60UL

void mainCRTStartup(void)
{
    static CRITICAL_SECTION section;
    LARGE_INTEGER began;
    LARGE_INTEGER ended;
    LARGE_INTEGER frequency;
    unsigned long price;
    char text[11];
    void *output = GetStdHandle(STD_OUTPUT_HANDLE);

    InitializeCriticalSection(&section);
    QueryPerformanceFrequency(&frequency);
    QueryPerformanceCounter(&began);
    for (unsigned long pair = 0; pair < PAIRS; pair++) {
        EnterCriticalSection(&section);
        LeaveCriticalSection(&section);
    }
    QueryPerformanceCounter(&ended);

    /* Nanoseconds a count, times the counts, a hundred thousandth of it for each pair. */
    price = (ended.low - began.low) * (1000000000UL / frequency.low / 8UL) / (PAIRS / 8UL);
    app_dec(price, text);
    app_report(output, "instructions a lock: ", text);
    app_report(output, "no more than it may be: ", price <= PRICE_MOST ? "yes" : "no");

    ExitProcess(0);
}
