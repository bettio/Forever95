/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The local time program: GetLocalTime twice, against the clock the harness
 * started at 2026-10-31 13:05:09, a Saturday, then for more than a second
 * against the tick count. It reports what it found in its exit status
 * (ADR-029). Built with BAD_BLOCK, it hands the call a block in the kernel's
 * half instead, which the call cannot report and so is a fault.
 */

#include "app_checks.h"
#include "app_support.h"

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

__declspec(dllimport) void __stdcall GetLocalTime(SYSTEMTIME *lpSystemTime);
__declspec(dllimport) unsigned long __stdcall GetTickCount(void);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);

/* A code no entry point sets, so an error that was set shows. */
#define UNTOUCHED_ERROR 0x20005A5AUL

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

/* The block and a guard right after it, which the call must not reach. */
static struct
{
    SYSTEMTIME time;
    unsigned char guard[16];
} block;

static unsigned long seconds_of(const SYSTEMTIME *time)
{
    return (unsigned long) time->wHour * 3600UL + (unsigned long) time->wMinute * 60UL +
           time->wSecond;
}

static unsigned long milliseconds_of(const SYSTEMTIME *time)
{
    return seconds_of(time) * 1000UL + time->wMilliseconds;
}

/* Looks this far apart: at most this many until a second begins, then these for the check. */
#define LOOK_APART 10
#define LOOKS_FOR_SECOND 150
#define LOOKS_AFTER 130
/* The PC's tick, 54.9 ms, in whole hundredths of a second, and two looks. */
#define TICK_LEAST 50
#define TICK_MOST 60
#define TWO_LOOKS 20

/*
 * The time goes on by the PC's tick, in whole hundredths, as Windows 95 told
 * it (Q76STAMP's lines), and keeps with the tick count over a second's end
 * too. The kernel hears where a second begins once one does, so the looks
 * that count start there, with next to none of it gone.
 */
static int milliseconds_run(void)
{
    SYSTEMTIME start;
    SYSTEMTIME last;
    SYSTEMTIME now;
    unsigned long began;
    long step;
    long error;
    int look;

    GetLocalTime(&start);
    for (look = 0; look < LOOKS_FOR_SECOND; look++) {
        Sleep(LOOK_APART);
        GetLocalTime(&now);
        if (now.wSecond != start.wSecond) {
            break;
        }
    }
    began = GetTickCount();
    start = now;
    last = now;
    if (look == LOOKS_FOR_SECOND || start.wMilliseconds > TICK_MOST) {
        return 0;
    }

    for (look = 0; look < LOOKS_AFTER; look++) {
        Sleep(LOOK_APART);
        GetLocalTime(&now);
        step = (long) (milliseconds_of(&now) - milliseconds_of(&last));
        error = (long) (milliseconds_of(&now) - milliseconds_of(&start) - (GetTickCount() - began));
        if (step != 0 && step != TICK_LEAST && step != TICK_MOST) {
            return 0;
        }
        if (error > TWO_LOOKS || error < -(TICK_MOST + TWO_LOOKS)) {
            return 0;
        }
        last = now;
    }

    return now.wMilliseconds % 10 == 0;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    unsigned long error;
    unsigned long first;
    SYSTEMTIME again;
    unsigned int index;
    int guard_kept = 1;

    SetLastError(UNTOUCHED_ERROR);

#ifdef BAD_BLOCK
    CALL(GetLocalTime((SYSTEMTIME *) 0xC0000000));
#endif

    app_fill(&block, 0x5A, sizeof(block));
    CALL(GetLocalTime(&block.time));
    first = seconds_of(&block.time);

    if (block.time.wYear == 2026 && block.time.wMonth == 10 && block.time.wDay == 31) {
        checks |= APP_LOCALTIME_DATE;
    }
    if (block.time.wDayOfWeek == 6) {
        checks |= APP_LOCALTIME_WEEKDAY;
    }
    /* The boot takes seconds, not the minute the clock has before 13:06. */
    if (block.time.wHour == 13 && block.time.wMinute == 5 && block.time.wSecond >= 9) {
        checks |= APP_LOCALTIME_TIME;
    }
    for (index = 0; index < sizeof(block.guard); index++) {
        guard_kept = guard_kept && block.guard[index] == 0x5A;
    }
    if (guard_kept) {
        checks |= APP_LOCALTIME_EXACT_SIZE;
    }

    CALL(GetLocalTime(&again));
    if (seconds_of(&again) >= first && seconds_of(&again) <= first + 2 && again.wDay == 31) {
        checks |= APP_LOCALTIME_STEADY;
    }

    CALL(error = GetLastError());
    if (error == UNTOUCHED_ERROR) {
        checks |= APP_LOCALTIME_LAST_ERROR;
    }
    if (milliseconds_run()) {
        checks |= APP_LOCALTIME_MILLISECONDS;
    }
    if (stack_balanced) {
        checks |= APP_LOCALTIME_STACK_BALANCE;
    }

    SetLastError(0);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
