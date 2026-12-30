/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The clocks that a program can read, for a PC on which a test has them slower
 * (tests/engine/slow_clock.c): over some seconds of the date's, the ticks and
 * the performance counter, which counts between two ticks as well, have to say
 * the same. The date is in whole hundredths, as Windows 95 tells it. And the
 * counter goes at one pace, over the ticks and between them: it can be read about
 * as often in each half of a tick. A bit of the exit code each.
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
#define CLOCKS_EVEN 0x08U

#define SECONDS 10
/* How far a tick and the waiting may put two readings apart, in milliseconds. */
#define TOLERANCE 70UL
/* A tick is a hundredth of a second, and a sleep ends at one. */
#define HALF_TICKS_PER_SECOND 200UL
#define HALVES 10UL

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

static unsigned long reads_until(unsigned long end)
{
    unsigned long reads = 0;
    Large now;

    do {
        QueryPerformanceCounter(&now);
        reads++;
    } while ((long) (end - now.low) > 0);

    return reads;
}

static int is_even(unsigned long half)
{
    unsigned long fewest = 0xFFFFFFFFUL;
    unsigned long most = 0;
    Large start;

    Sleep(1);
    QueryPerformanceCounter(&start);
    for (unsigned long at = 1; at <= HALVES; at++) {
        unsigned long reads = reads_until(start.low + at * half);

        fewest = reads < fewest ? reads : fewest;
        most = reads > most ? reads : most;
    }

    return most < 3 * fewest;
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
    if (is_even(frequency.low / HALF_TICKS_PER_SECOND)) {
        bits |= CLOCKS_EVEN;
    }
    ExitProcess(bits);
}
