/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The clocks that a program can read, for a PC on which a test has them slower
 * (tests/engine/slow_clock.c): over some seconds of the date's, the ticks and
 * the performance counter, which counts between two ticks as well, have to say
 * the same. The date is in whole hundredths, as Windows 95 tells it. A bit of
 * the exit code each.
 */

typedef struct
{
    unsigned short date[4];
    unsigned short hour;
    unsigned short minute;
    unsigned short second;
    unsigned short milliseconds;
} SystemTime;

typedef struct
{
    unsigned long low;
    unsigned long high;
} Large;

__declspec(dllimport) void __stdcall GetLocalTime(SystemTime *time);
__declspec(dllimport) unsigned long __stdcall GetTickCount(void);
__declspec(dllimport) int __stdcall QueryPerformanceCounter(Large *count);
__declspec(dllimport) int __stdcall QueryPerformanceFrequency(Large *frequency);
__declspec(dllimport) void __stdcall Sleep(unsigned long milliseconds);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int exit_code);

#define CLOCKS_DATE 0x01U
#define CLOCKS_COUNTER 0x02U
#define CLOCKS_HUNDREDTHS 0x04U

#define SECONDS 10
/* How far a tick and the waiting may put two readings apart, in milliseconds. */
#define TOLERANCE 70UL

static int are_hundredths = 1;

static void wait_for_second(void)
{
    SystemTime before;
    SystemTime now;

    GetLocalTime(&before);
    do {
        Sleep(1);
        GetLocalTime(&now);
        are_hundredths &= now.milliseconds % 10 == 0;
    } while (now.second == before.second);
}

static int is_near(unsigned long milliseconds, unsigned long expected)
{
    return milliseconds + TOLERANCE >= expected && milliseconds <= expected + TOLERANCE;
}

void mainCRTStartup(void)
{
    unsigned int bits = 0;
    unsigned long ticks;
    unsigned long counted;
    Large frequency;
    Large before;
    Large after;

    QueryPerformanceFrequency(&frequency);
    wait_for_second();
    ticks = GetTickCount();
    QueryPerformanceCounter(&before);
    for (int second = 0; second < SECONDS; second++) {
        wait_for_second();
    }
    ticks = GetTickCount() - ticks;
    QueryPerformanceCounter(&after);
    counted = (after.low - before.low) / (frequency.low / 1000UL);

    if (is_near(ticks, SECONDS * 1000UL)) {
        bits |= CLOCKS_DATE;
    }
    if (is_near(counted, ticks)) {
        bits |= CLOCKS_COUNTER;
    }
    if (are_hundredths) {
        bits |= CLOCKS_HUNDREDTHS;
    }
    ExitProcess(bits);
}
