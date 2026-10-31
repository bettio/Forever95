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
 * started at 2026-10-31 13:05:09, a Saturday. It reports what it found in
 * its exit status (ADR-029). Built with BAD_BLOCK, it hands the call a block
 * in the kernel's half instead, which the call cannot report and so is a
 * fault.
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
    if (block.time.wMilliseconds == 0) {
        checks |= APP_LOCALTIME_MILLISECONDS;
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
    if (stack_balanced) {
        checks |= APP_LOCALTIME_STACK_BALANCE;
    }

    SetLastError(0);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
