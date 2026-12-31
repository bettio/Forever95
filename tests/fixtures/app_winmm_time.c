/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * WINMM's time calls (ADR-389). timeGetTime moves in steps under the kernel's
 * 10 ms tick and keeps to GetTickCount. timeGetDevCaps says 1 to 1,000,000 ms,
 * and the periods outside that are refused. A one-shot timer calls back once
 * with its id and the user's value, and is gone by then: killing it is refused,
 * from its callback too. A periodic timer of 20 ms calls back about 25 times in
 * half a second, and not once after its kill; a second kill is refused, and so
 * are timers with no delay, too long a delay or no callback. A timer may set an
 * event instead, which stays set though the flag speaks of a pulse, and a
 * periodic one may kill itself from its own callback. A kill made while holding
 * what the timer's callback waits for returns at once, as Windows 95's waits
 * for no callback; the callback under way ends after it, and no other starts.
 *
 * Every timer calls back on one thread, not the program's, at the highest
 * priority, and one after another: while a callback sleeps for 100 ms a timer
 * of 10 ms is not called at all, and then once for each period it missed.
 * Twenty timers at once are all called. It reports what it found in its exit
 * status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) unsigned long __stdcall GetTickCount(void);
__declspec(dllimport) unsigned long __stdcall GetCurrentThreadId(void);
__declspec(dllimport) void *__stdcall GetCurrentThread(void);
__declspec(dllimport) int __stdcall GetThreadPriority(void *hThread);
__declspec(dllimport) void *__stdcall CreateEventA(void *lpEventAttributes, int bManualReset,
                                                   int bInitialState, const char *lpName);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);

/* The SDK's layout, which our KERNEL32 keeps. */
typedef struct
{
    void *DebugInfo;
    long LockCount;
    long RecursionCount;
    void *OwningThread;
    void *LockSemaphore;
    unsigned long SpinCount;
} CRITICAL_SECTION;

__declspec(dllimport) void __stdcall InitializeCriticalSection(CRITICAL_SECTION *section);
__declspec(dllimport) void __stdcall EnterCriticalSection(CRITICAL_SECTION *section);
__declspec(dllimport) void __stdcall LeaveCriticalSection(CRITICAL_SECTION *section);
__declspec(dllimport) void __stdcall DeleteCriticalSection(CRITICAL_SECTION *section);

typedef struct
{
    unsigned int wPeriodMin;
    unsigned int wPeriodMax;
} TIMECAPS;

/* MMTIME with its union's largest member, the SMPTE time with its padding. */
typedef struct
{
    unsigned int wType;
    union
    {
        unsigned long ms;
        unsigned char smpte[8];
    } u;
} MMTIME;

typedef void(__stdcall *TIMECALLBACK)(unsigned int uTimerID, unsigned int uMsg,
                                      unsigned long dwUser, unsigned long dw1, unsigned long dw2);

__declspec(dllimport) unsigned long __stdcall timeGetTime(void);
__declspec(dllimport) unsigned int __stdcall timeGetDevCaps(TIMECAPS *ptc, unsigned int cbtc);
__declspec(dllimport) unsigned int __stdcall timeGetSystemTime(MMTIME *pmmt, unsigned int cbmmt);
__declspec(dllimport) unsigned int __stdcall timeBeginPeriod(unsigned int uPeriod);
__declspec(dllimport) unsigned int __stdcall timeEndPeriod(unsigned int uPeriod);
__declspec(dllimport) unsigned int __stdcall timeSetEvent(unsigned int uDelay,
                                                          unsigned int uResolution,
                                                          TIMECALLBACK lpTimeProc,
                                                          unsigned long dwUser,
                                                          unsigned int fuEvent);
__declspec(dllimport) unsigned int __stdcall timeKillEvent(unsigned int uTimerID);

#define TIMERR_NOERROR 0U
#define TIME_MS 1U
#define TIMERR_NOCANDO 97U
#define TIME_ONESHOT 0x0000U
#define TIME_PERIODIC 0x0001U
#define TIME_CALLBACK_EVENT_SET 0x0010U
#define TIME_CALLBACK_EVENT_PULSE 0x0020U
#define MMSYSERR_INVALPARAM 11U
#define THREAD_PRIORITY_TIME_CRITICAL 15
#define MANY 20
#define WAIT_OBJECT_0 0UL
#define USER_VALUE 0x1040ABCDUL
#define STEPS_MS 300UL

static volatile long fired;
static volatile unsigned int fired_id;
static volatile unsigned long fired_user;
static volatile unsigned int fired_message = 0xFFFF;
static volatile unsigned long fired_first = 0xFFFF;
static volatile unsigned long fired_second = 0xFFFF;
static volatile long periodic_fired;
static volatile long self_fired;
static volatile unsigned int self_id;
static volatile unsigned int self_kill_answer = 0xFFFF;

static CRITICAL_SECTION held;
static volatile long blocked_calls = 0;

static volatile unsigned int once_kill_answer = 0xFFFF;
static volatile unsigned long slow_thread;
static volatile unsigned long quick_thread;
static volatile int slow_priority;
static volatile long under_way;
static volatile long beside;
static volatile long quick_fired;
static volatile long quick_meanwhile = -1;
static volatile long many_fired[MANY];

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static void __stdcall once(unsigned int id, unsigned int message, unsigned long user,
                           unsigned long first, unsigned long second)
{
    fired_id = id;
    fired_user = user;
    fired_message = message;
    fired_first = first;
    fired_second = second;
    once_kill_answer = timeKillEvent(id);
    fired++;
}

static void __stdcall periodic(unsigned int id, unsigned int message, unsigned long user,
                               unsigned long first, unsigned long second)
{
    (void) id;
    (void) message;
    (void) user;
    (void) first;
    (void) second;
    periodic_fired++;
}

static void __stdcall kills_itself(unsigned int id, unsigned int message, unsigned long user,
                                   unsigned long first, unsigned long second)
{
    (void) message;
    (void) user;
    (void) first;
    (void) second;
    self_fired++;
    if (self_fired == 1) {
        self_kill_answer = timeKillEvent(id);
    }
}

/* Waits for what the main thread holds while it kills this timer. */
static void __stdcall blocks(unsigned int id, unsigned int message, unsigned long user,
                             unsigned long first, unsigned long second)
{
    (void) id;
    (void) message;
    (void) user;
    (void) first;
    (void) second;
    blocked_calls++;
    EnterCriticalSection(&held);
    LeaveCriticalSection(&held);
}

/* Sleeps for 100 ms, and counts what the quick timer does meanwhile. */
static void __stdcall slow(unsigned int id, unsigned int message, unsigned long user,
                           unsigned long first, unsigned long second)
{
    long before = quick_fired;

    (void) id;
    (void) message;
    (void) user;
    (void) first;
    (void) second;
    slow_thread = GetCurrentThreadId();
    slow_priority = GetThreadPriority(GetCurrentThread());
    beside += under_way;
    under_way++;
    Sleep(100);
    under_way--;
    quick_meanwhile = quick_fired - before;
}

static void __stdcall quick(unsigned int id, unsigned int message, unsigned long user,
                            unsigned long first, unsigned long second)
{
    (void) id;
    (void) message;
    (void) user;
    (void) first;
    (void) second;
    quick_thread = GetCurrentThreadId();
    beside += under_way;
    quick_fired++;
}

static void __stdcall one_of_many(unsigned int id, unsigned int message, unsigned long user,
                                  unsigned long first, unsigned long second)
{
    (void) id;
    (void) message;
    (void) first;
    (void) second;
    many_fired[user]++;
}

/* timeGetTime over 300 ms: never back, at least one step under the tick, and with GetTickCount. */
static int steps_under_tick(void)
{
    unsigned long start = timeGetTime();
    unsigned long previous = start;
    unsigned long now = start;
    int fine = 0;
    int backwards = 0;

    while (now - start < STEPS_MS) {
        CALL(now = timeGetTime());
        if (now < previous) {
            backwards = 1;
        } else if (now != previous && now - previous < 10) {
            fine = 1;
        }
        previous = now;
    }

    unsigned long tick = GetTickCount();

    CALL(now = timeGetTime());

    return fine && !backwards && (now >= tick ? now - tick : tick - now) <= 20;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    TIMECAPS caps = {0, 0};
    MMTIME time = {0, {0}};
    unsigned long before;
    unsigned int id;
    unsigned int answer;
    unsigned int many[MANY];
    int called = 0;
    void *event;

    if (steps_under_tick()) {
        checks |= APP_TIME_STEPS;
    }
    if (timeGetDevCaps(&caps, sizeof(caps)) == TIMERR_NOERROR && caps.wPeriodMin == 1 &&
        caps.wPeriodMax == 1000000 && timeGetDevCaps(&caps, 0) == TIMERR_NOCANDO &&
        timeBeginPeriod(1) == TIMERR_NOERROR && timeEndPeriod(1) == TIMERR_NOERROR &&
        timeBeginPeriod(0) == TIMERR_NOCANDO) {
        checks |= APP_TIME_CAPS;
    }
    /* Written in milliseconds, as timeGetTime counts; nothing into one too small. */
    before = timeGetTime();
    if (timeGetSystemTime(&time, sizeof(time)) == TIMERR_NOERROR && time.wType == TIME_MS &&
        time.u.ms - before < 1000 && timeGetSystemTime(&time, 4) == TIMERR_NOERROR) {
        time.wType = 0;
        if (timeGetSystemTime(&time, 4) == TIMERR_NOERROR && time.wType == 0) {
            checks |= APP_TIME_SYSTEM;
        }
    }

    CALL(id = timeSetEvent(50, 10, once, USER_VALUE, TIME_ONESHOT));
    CALL(Sleep(300));
    if (id != 0 && fired == 1 && fired_id == id && fired_user == USER_VALUE &&
        fired_message == 0 && fired_first == 0 && fired_second == 0 &&
        once_kill_answer == MMSYSERR_INVALPARAM && timeKillEvent(id) == MMSYSERR_INVALPARAM) {
        checks |= APP_TIME_ONESHOT;
    }

    CALL(id = timeSetEvent(20, 0, periodic, 0, TIME_PERIODIC));
    CALL(Sleep(500));
    if (id != 0 && timeKillEvent(id) == TIMERR_NOERROR) {
        long counted = periodic_fired;

        CALL(Sleep(100));
        if (counted >= 15 && counted <= 35 && periodic_fired == counted) {
            checks |= APP_TIME_PERIODIC;
        }
        if (timeKillEvent(id) == MMSYSERR_INVALPARAM && timeKillEvent(0) == MMSYSERR_INVALPARAM) {
            checks |= APP_TIME_KILL;
        }
    }

    if (timeSetEvent(0, 0, once, 0, TIME_ONESHOT) == 0 &&
        timeSetEvent(1000001, 0, once, 0, TIME_ONESHOT) == 0 &&
        timeSetEvent(10, 0, 0, 0, TIME_ONESHOT) == 0) {
        checks |= APP_TIME_BAD;
    }

    CALL(event = CreateEventA(0, 0, 0, 0));
    CALL(id = timeSetEvent(30, 0, (TIMECALLBACK) event, 0, TIME_PERIODIC | TIME_CALLBACK_EVENT_SET));
    if (id != 0 && WaitForSingleObject(event, 500) == WAIT_OBJECT_0 &&
        timeKillEvent(id) == TIMERR_NOERROR) {
        /* Nobody waits as it comes, and it is there afterwards. */
        CALL(WaitForSingleObject(event, 0));
        CALL(id = timeSetEvent(30, 0, (TIMECALLBACK) event, 0, TIME_CALLBACK_EVENT_PULSE));
        CALL(Sleep(150));
        if (id != 0 && WaitForSingleObject(event, 0) == WAIT_OBJECT_0) {
            checks |= APP_TIME_EVENT;
        }
    }
    CALL(CloseHandle(event));

    CALL(self_id = timeSetEvent(10, 0, kills_itself, 0, TIME_PERIODIC));
    CALL(Sleep(300));
    if (self_id != 0 && self_fired == 1 && self_kill_answer == TIMERR_NOERROR &&
        timeKillEvent(self_id) == MMSYSERR_INVALPARAM) {
        checks |= APP_TIME_SELF_KILL;
    }

    CALL(InitializeCriticalSection(&held));
    CALL(EnterCriticalSection(&held));
    CALL(id = timeSetEvent(10, 0, blocks, 0, TIME_PERIODIC));
    for (int wait = 0; wait < 100 && blocked_calls == 0; wait++) {
        CALL(Sleep(10));
    }
    CALL(answer = timeKillEvent(id));
    /* Held past the next period: behind when its callback returns, the timer catches up nothing. */
    CALL(Sleep(50));
    CALL(LeaveCriticalSection(&held));
    CALL(Sleep(100));
    if (id != 0 && answer == TIMERR_NOERROR && blocked_calls == 1 &&
        timeKillEvent(id) == MMSYSERR_INVALPARAM) {
        checks |= APP_TIME_KILL_RUNNING;
    }
    CALL(DeleteCriticalSection(&held));

    /* The quick one is called some three times first, then held up, then for all it missed. */
    CALL(id = timeSetEvent(10, 0, quick, 0, TIME_PERIODIC));
    CALL(answer = timeSetEvent(35, 0, slow, 0, TIME_ONESHOT));
    CALL(Sleep(300));
    if (id != 0 && answer != 0 && timeKillEvent(id) == TIMERR_NOERROR && slow_thread != 0) {
        if (slow_thread == quick_thread && slow_thread != GetCurrentThreadId() &&
            slow_priority == THREAD_PRIORITY_TIME_CRITICAL) {
            checks |= APP_TIME_ONE_THREAD;
        }
        if (beside == 0 && quick_meanwhile == 0) {
            checks |= APP_TIME_NONE_BESIDE;
        }
        if (quick_fired >= 25) {
            checks |= APP_TIME_CATCH_UP;
        }
    }

    for (int one = 0; one < MANY; one++) {
        CALL(many[one] = timeSetEvent(20, 0, one_of_many, (unsigned long) one, TIME_PERIODIC));
    }
    CALL(Sleep(200));
    for (int one = 0; one < MANY; one++) {
        CALL(answer = timeKillEvent(many[one]));
        called += many[one] != 0 && answer == TIMERR_NOERROR && many_fired[one] != 0;
    }
    if (called == MANY) {
        checks |= APP_TIME_MANY;
    }

    if (stack_balanced) {
        checks |= APP_TIME_STACK_BALANCE;
    }
    CALL(ExitProcess(APP_CHECKS_STATUS(checks)));
}
