/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Time keeps running through long kernel calls (ADR-351). One second by the
 * real-time clock is filled with copies that each take a good part of it,
 * made by RtlMoveMemory, which has no interruptible section of its own; the
 * tick count has to move on by about a hundred meanwhile. A kernel that ran
 * with interrupts off would keep one tick a call at most, latched until the
 * call returns.
 */

#include "app_checks.h"

typedef struct
{
    unsigned short wYear;
    unsigned short wMonth;
    unsigned short wDayOfWeek;
    unsigned short wDay;
    unsigned short wHour;
    unsigned short wMinute;
    unsigned short wSecond;
    unsigned short wMilliseconds;
} SYSTEMTIME;

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void __stdcall GetLocalTime(SYSTEMTIME *lpSystemTime);
__declspec(dllimport) unsigned long __stdcall GetTickCount(void);
__declspec(dllimport) void __stdcall RtlMoveMemory(void *Destination, const void *Source,
                                                   unsigned long Length);
__declspec(dllimport) void *__stdcall VirtualAlloc(void *lpAddress, unsigned long dwSize,
                                                   unsigned long flAllocationType,
                                                   unsigned long flProtect);

#define MEM_COMMIT 0x1000UL
#define MEM_RESERVE 0x2000UL
#define PAGE_READWRITE 0x04UL

/*
 * The copies grow from the first size until no more than a quarter of the
 * limit fill a second: the second measured after may run faster, as the host
 * is less busy, and still hold no more than the limit.
 */
#define FIRST_SIZE 0x00040000UL
#define LAST_SIZE 0x02000000UL

static unsigned short second_now(void)
{
    SYSTEMTIME now;

    GetLocalTime(&now);

    return now.wSecond;
}

/* At the start of a second by the clock, give or take a copy. */
static void wait_for_edge(void)
{
    unsigned short start = second_now();

    while (second_now() == start) {
    }
}

/* How many copies of size bytes fit in the second that starts now. */
static unsigned long copies_in_a_second(char *destination, const char *source,
                                        unsigned long size)
{
    unsigned short second = second_now();
    unsigned long copies = 0;

    while (second_now() == second) {
        RtlMoveMemory(destination, source, size);
        copies++;
    }

    return copies;
}

void mainCRTStartup(void)
{
    unsigned long bits = 0;
    unsigned long size = FIRST_SIZE;
    unsigned long copies;
    unsigned long before;
    unsigned long ticks;
    char *source = (char *) VirtualAlloc(0, LAST_SIZE, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    char *destination =
        (char *) VirtualAlloc(0, LAST_SIZE, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);

    if (source == 0 || destination == 0) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }

    for (;;) {
        wait_for_edge();
        if (copies_in_a_second(destination, source, size) <= APP_KTIME_CALLS_LIMIT / 4 ||
            size == LAST_SIZE) {
            break;
        }
        size *= 2;
    }

    wait_for_edge();
    before = GetTickCount();
    copies = copies_in_a_second(destination, source, size);
    ticks = (GetTickCount() - before) / 10;

    if (copies <= APP_KTIME_CALLS_LIMIT) {
        bits |= APP_KTIME_CALLS_LONG;
    }
    if (ticks >= APP_KTIME_TICKS_WANTED && ticks <= APP_KTIME_TICKS_LIMIT) {
        bits |= APP_KTIME_TICKS_KEPT;
    }

    ExitProcess(APP_CHECKS_STATUS(bits));
}
