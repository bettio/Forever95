/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

/*
 * WINMM's time calls (ADR-389). timeGetTime is the kernel's milliseconds,
 * exact to the millisecond (private call 0xF042).
 *
 * All of a program's timeSetEvent timers call back on one thread of WINMM's,
 * one after another, as on Windows 95: no callback ever runs beside another,
 * which programs may count on, and one that takes its time holds up the rest.
 * Of two that are due, the one due first is first. A periodic timer that has fallen behind
 * calls back once for each period, at once, so that it is called back as often
 * as its period says. The thread comes with the first timer, at Windows 95's
 * priority, and stays for the next ones.
 *
 * A one-shot timer is gone as it calls back; a periodic one may kill itself
 * from its own callback. A kill waits for nothing: no callback starts once it
 * is made, and one already under way runs to its end after the kill has
 * returned. Windows 95's timeKillEvent does not wait for a callback (a kill
 * that waits came with Windows XP's TIME_KILL_SYNCHRONOUS), and a program may
 * kill a timer while holding a lock its callback is waiting for, where a kill
 * that waited would never return.
 */

#include "winmm.h"

#define TIME_PERIODIC 0x0001U
#define TIME_CALLBACK_EVENT_SET 0x0010U
#define TIME_CALLBACK_EVENT_PULSE 0x0020U
#define TIME_PERIOD_MIN 1U
#define TIME_PERIOD_MAX 1000000U

typedef void(WINAPI *TIMECALLBACK)(UINT id, UINT message, DWORD user, DWORD first, DWORD second);

typedef struct Timer Timer;

struct Timer
{
    UINT id;
    UINT delay;
    UINT flags;
    DWORD callback;
    DWORD user;
    /* When it is due, as timeGetTime counts. */
    DWORD next;
    Timer *after;
};

/* The program's timers, the oldest first, read and changed with winmm_lock held. */
static Timer *timers;
static UINT last_id;
/* Sets the timers' thread to look at them again; 0 until the first timer makes them both. */
static HANDLE timers_changed;

DWORD WINAPI timeGetTime(void)
{
    DWORD id = WINMM_TIME_CALL;

    __asm__ __volatile__("int $0x30" : "+a"(id) : : "memory");

    return id;
}

/*
 * The time as an MMTIME in milliseconds, written only into one large enough;
 * the answer is TIMERR_NOERROR either way (PROVISIONAL until A1).
 */
MMRESULT WINAPI timeGetSystemTime(MMTIME *time, UINT size)
{
    if (time != 0 && size >= sizeof(MMTIME)) {
        time->wType = TIME_MS;
        time->u.ms = timeGetTime();
    }

    return TIMERR_NOERROR;
}

MMRESULT WINAPI timeGetDevCaps(TIMECAPS *caps, UINT size)
{
    if (caps == 0 || size < sizeof(TIMECAPS)) {
        return TIMERR_NOCANDO;
    }
    caps->wPeriodMin = TIME_PERIOD_MIN;
    caps->wPeriodMax = TIME_PERIOD_MAX;

    return TIMERR_NOERROR;
}

MMRESULT WINAPI timeBeginPeriod(UINT period)
{
    return period < TIME_PERIOD_MIN || period > TIME_PERIOD_MAX ? TIMERR_NOCANDO : TIMERR_NOERROR;
}

MMRESULT WINAPI timeEndPeriod(UINT period)
{
    return period < TIME_PERIOD_MIN || period > TIME_PERIOD_MAX ? TIMERR_NOCANDO : TIMERR_NOERROR;
}

/* An event is set, and stays set, by either of the two flags: Windows 95 pulses none. */
static void fire(const Timer *timer)
{
    if ((timer->flags & (TIME_CALLBACK_EVENT_SET | TIME_CALLBACK_EVENT_PULSE)) != 0) {
        SetEvent((HANDLE) timer->callback);
    } else {
        ((TIMECALLBACK) timer->callback)(timer->id, 0, timer->user, 0, 0);
    }
}

/* Where the timer of @p id hangs, or where a new one goes: no timer has 0. */
static Timer **link_of(UINT id)
{
    Timer **link = &timers;

    while (*link != 0 && (*link)->id != id) {
        link = &(*link)->after;
    }

    return link;
}

static BOOL forget(UINT id)
{
    Timer **link = link_of(id);
    Timer *timer = *link;

    if (timer == 0) {
        return FALSE;
    }
    *link = timer->after;
    HeapFree(GetProcessHeap(), 0, timer);

    return TRUE;
}

static Timer *first_due(void)
{
    Timer *first = timers;

    for (Timer *timer = timers; timer != 0; timer = timer->after) {
        if ((long) (timer->next - first->next) < 0) {
            first = timer;
        }
    }

    return first;
}

static DWORD WINAPI run_timers(void *parameter)
{
    (void) parameter;
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);

    for (;;) {
        DWORD wait = INFINITE;
        Timer *due;
        Timer called;

        EnterCriticalSection(&winmm_lock);
        due = first_due();
        if (due != 0) {
            long left = (long) (due->next - timeGetTime());

            wait = left > 0 ? (DWORD) left : 0;
        }
        if (wait == 0) {
            called = *due;
            if ((called.flags & TIME_PERIODIC) != 0) {
                due->next += due->delay;
            } else {
                (void) forget(called.id);
            }
        }
        LeaveCriticalSection(&winmm_lock);

        if (wait == 0) {
            fire(&called);
        } else {
            WaitForSingleObject(timers_changed, wait);
        }
    }
}

/* The timers' thread, made with the first of them. It holds WINMM, which must not go under it. */
static BOOL thread_ready(void)
{
    HANDLE thread;
    DWORD thread_id;

    if (timers_changed != 0) {
        return TRUE;
    }
    timers_changed = CreateEventA(0, FALSE, FALSE, 0);
    if (timers_changed == 0) {
        return FALSE;
    }
    thread = CreateThread(0, 0, run_timers, 0, 0, &thread_id);
    if (thread == 0) {
        CloseHandle(timers_changed);
        timers_changed = 0;
        return FALSE;
    }
    CloseHandle(thread);
    (void) LoadLibraryA("WINMM.DLL");

    return TRUE;
}

UINT WINAPI timeSetEvent(UINT delay, UINT resolution, DWORD callback, DWORD user, UINT flags)
{
    Timer *timer;
    UINT id = 0;

    if (delay < TIME_PERIOD_MIN || delay > TIME_PERIOD_MAX || resolution > TIME_PERIOD_MAX ||
        callback == 0) {
        return 0;
    }
    timer = HeapAlloc(GetProcessHeap(), 0, sizeof(*timer));
    if (timer == 0) {
        return 0;
    }

    EnterCriticalSection(&winmm_lock);
    if (thread_ready()) {
        id = ++last_id != 0 ? last_id : ++last_id;
        timer->id = id;
        timer->delay = delay;
        timer->flags = flags;
        timer->callback = callback;
        timer->user = user;
        timer->next = timeGetTime() + delay;
        timer->after = 0;
        *link_of(0) = timer;
    }
    LeaveCriticalSection(&winmm_lock);

    if (id == 0) {
        HeapFree(GetProcessHeap(), 0, timer);
    } else {
        SetEvent(timers_changed);
    }

    return id;
}

/* A timer that is gone, or never was, is no parameter for it. */
MMRESULT WINAPI timeKillEvent(UINT id)
{
    BOOL known;

    EnterCriticalSection(&winmm_lock);
    known = forget(id);
    LeaveCriticalSection(&winmm_lock);

    return known ? TIMERR_NOERROR : MMSYSERR_INVALPARAM;
}
