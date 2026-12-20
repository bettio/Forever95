/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The counter program: QueryPerformanceFrequency answers Windows 95's rate,
 * the PIT's input clock; QueryPerformanceCounter never goes back, moves within
 * a tick, and keeps that rate against the tick count over a sleep. With
 * /late it reads nothing until the kernel has measured the timestamp
 * counter's rate (ADR-416). It reports what it found in its exit status
 * (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) int __stdcall QueryPerformanceFrequency(unsigned long *lpFrequency);
__declspec(dllimport) int __stdcall QueryPerformanceCounter(unsigned long *lpPerformanceCount);
__declspec(dllimport) unsigned long __stdcall GetTickCount(void);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);
__declspec(dllimport) char *__stdcall GetCommandLineA(void);

#define ERROR_NOACCESS 998UL
#define WINDOWS_95_RATE 1193180UL
#define READS 2000
/* The kernel measures the counter's rate over its first 16 timer periods, then every 128. */
#define LATE_MS 400UL
#define SLEEP_MS 300UL
/* A tick is 10 ms; the two clocks' readings around the sleep may each be one tick apart. */
#define SLACK_MS 25L

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

/* The low and high halves of a LARGE_INTEGER. */
static unsigned long count[2];
static unsigned long previous[2];

static int later_or_same(void)
{
    return count[1] > previous[1] || (count[1] == previous[1] && count[0] >= previous[0]);
}

static int frequency_right(void)
{
    int answer;

    count[0] = count[1] = 0x5A5A5A5AUL;
    CALL(answer = QueryPerformanceFrequency(count));

    return answer == 1 && count[0] == WINDOWS_95_RATE && count[1] == 0;
}

/*
 * Never back, and more than one value within one tick of GetTickCount: the
 * most any tick of the loop saw, as the first may have little of itself left.
 */
static int monotonic_and_fine(int *fine)
{
    unsigned long tick = GetTickCount();
    int values_in_tick = 0;
    int most_in_a_tick = 0;
    int answer;

    CALL(answer = QueryPerformanceCounter(previous));
    if (answer != 1) {
        return 0;
    }
    for (int read = 0; read < READS; read++) {
        unsigned long now;

        CALL(answer = QueryPerformanceCounter(count));
        if (answer != 1 || !later_or_same()) {
            return 0;
        }
        now = GetTickCount();
        if (now != tick) {
            tick = now;
            values_in_tick = 0;
        } else if (count[0] != previous[0] || count[1] != previous[1]) {
            values_in_tick++;
            if (values_in_tick > most_in_a_tick) {
                most_in_a_tick = values_in_tick;
            }
        }
        previous[0] = count[0];
        previous[1] = count[1];
    }
    *fine = most_in_a_tick >= 2;

    return 1;
}

/* Over a sleep, the counter's milliseconds and the tick count's agree. */
static int rate_right(void)
{
    unsigned long start_ticks;
    unsigned long end_ticks;
    unsigned long start[2];

    QueryPerformanceCounter(start);
    start_ticks = GetTickCount();
    Sleep(SLEEP_MS);
    QueryPerformanceCounter(count);
    end_ticks = GetTickCount();

    if (count[1] != start[1]) {
        return 0;
    }
    long counter_ms = (long) ((count[0] - start[0]) / (WINDOWS_95_RATE / 1000UL));
    long tick_ms = (long) (end_ticks - start_ticks);
    long apart = counter_ms - tick_ms;

    return tick_ms >= (long) SLEEP_MS - 10L && apart <= SLACK_MS && apart >= -SLACK_MS;
}

/* PROVISIONAL, as the kernel's rule is: FALSE and ERROR_NOACCESS for a buffer it cannot write. */
static int bad_buffer_right(void)
{
    int answer[2];

    SetLastError(0);
    CALL(answer[0] = QueryPerformanceFrequency((unsigned long *) 0x1000));
    unsigned long error = GetLastError();
    CALL(answer[1] = QueryPerformanceCounter(0));

    return answer[0] == 0 && error == ERROR_NOACCESS && answer[1] == 0 &&
           GetLastError() == ERROR_NOACCESS;
}

static int has_word(const char *line, const char *word)
{
    for (; *line != '\0'; line++) {
        const char *a = line;
        const char *b = word;

        while (*b != '\0' && *a == *b) {
            a++;
            b++;
        }
        if (*b == '\0') {
            return 1;
        }
    }

    return 0;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    int fine = 0;

    if (has_word(GetCommandLineA(), "/late")) {
        CALL(Sleep(LATE_MS));
    }
    if (frequency_right()) {
        checks |= APP_PERFCOUNTER_FREQUENCY;
    }
    if (monotonic_and_fine(&fine)) {
        checks |= APP_PERFCOUNTER_MONOTONIC;
    }
    if (fine) {
        checks |= APP_PERFCOUNTER_FINE;
    }
    if (rate_right()) {
        checks |= APP_PERFCOUNTER_RATE;
    }
    if (bad_buffer_right()) {
        checks |= APP_PERFCOUNTER_BAD_BUFFER;
    }
    if (stack_balanced) {
        checks |= APP_PERFCOUNTER_STACK_BALANCE;
    }

    SetLastError(0);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
