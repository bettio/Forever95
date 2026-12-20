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
 * exact to the millisecond (private call 0xF042). Each timeSetEvent timer is a
 * thread of WINMM's own, waiting until its next deadline or its kill. Since
 * the kernel's waits end on its 10 ms tick, a periodic timer whose wait ran
 * past one or more of its deadlines calls back once for each, at once, so
 * that it is called back as often as its period says (PROVISIONAL until A1
 * measures Windows 95's). A timer may kill itself from its own callback.
 *
 * A kill waits for nothing: no callback starts once it is made, and one
 * already under way runs to its end after the kill has returned. Windows 95's
 * timeKillEvent does not wait for a callback (a kill that waits came with
 * Windows XP's TIME_KILL_SYNCHRONOUS), and a program may kill a timer while
 * holding a lock its callback is waiting for, where a kill that waited would
 * never return.
 */

#include "winmm.h"

#define TIME_PERIODIC 0x0001U
#define TIME_CALLBACK_EVENT_SET 0x0010U
#define TIME_CALLBACK_EVENT_PULSE 0x0020U
#define TIME_PERIOD_MIN 1U
#define TIME_PERIOD_MAX 1000000U
#define TIMERS 16

typedef void(WINAPI *TIMECALLBACK)(UINT id, UINT message, DWORD user, DWORD first, DWORD second);

typedef struct
{
    /* 0 for a free slot. */
    UINT id;
    UINT delay;
    UINT flags;
    DWORD callback;
    DWORD user;
    HANDLE stop;
    HANDLE thread;
    volatile BOOL killed;
} Timer;

static Timer timers[TIMERS];
static UINT next_id = 1;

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

static void fire(Timer *timer)
{
    if ((timer->flags & TIME_CALLBACK_EVENT_SET) != 0) {
        SetEvent((HANDLE) timer->callback);
    } else if ((timer->flags & TIME_CALLBACK_EVENT_PULSE) != 0) {
        /*
         * Our KERNEL32 has no PulseEvent: set and reset. SetEvent readies its
         * waiters at once, so the reset takes nothing from them (PROVISIONAL).
         */
        SetEvent((HANDLE) timer->callback);
        ResetEvent((HANDLE) timer->callback);
    } else {
        ((TIMECALLBACK) timer->callback)(timer->id, 0, timer->user, 0, 0);
    }
}

/* A timer's slot back, its handles closed, by its own thread at its end. */
static void release(Timer *timer)
{
    CloseHandle(timer->stop);
    CloseHandle(timer->thread);
    timer->id = 0;
}

static DWORD WINAPI run_timer(void *parameter)
{
    Timer *timer = (Timer *) parameter;
    DWORD next = timeGetTime() + timer->delay;

    while (!timer->killed) {
        DWORD now = timeGetTime();
        DWORD wait = (long) (next - now) > 0 ? next - now : 0;

        if (WaitForSingleObject(timer->stop, wait) == WAIT_OBJECT_0) {
            break;
        }
        while (!timer->killed) {
            fire(timer);
            next += timer->delay;
            if ((timer->flags & TIME_PERIODIC) == 0 || (long) (timeGetTime() - next) < 0) {
                break;
            }
        }
        if ((timer->flags & TIME_PERIODIC) == 0) {
            break;
        }
    }
    /* Fired once, or killed from anywhere: no kill waits for this thread to give the slot back. */
    EnterCriticalSection(&winmm_lock);
    release(timer);
    LeaveCriticalSection(&winmm_lock);

    return 0;
}

UINT WINAPI timeSetEvent(UINT delay, UINT resolution, DWORD callback, DWORD user, UINT flags)
{
    Timer *timer = 0;
    DWORD thread_id;

    if (delay < TIME_PERIOD_MIN || delay > TIME_PERIOD_MAX || resolution > TIME_PERIOD_MAX ||
        callback == 0) {
        return 0;
    }
    EnterCriticalSection(&winmm_lock);
    for (int i = 0; i < TIMERS && timer == 0; i++) {
        if (timers[i].id == 0) {
            timer = &timers[i];
        }
    }
    if (timer == 0) {
        LeaveCriticalSection(&winmm_lock);
        return 0;
    }
    timer->id = next_id++;
    if (next_id == 0) {
        next_id = 1;
    }
    timer->delay = delay;
    timer->flags = flags;
    timer->callback = callback;
    timer->user = user;
    timer->killed = FALSE;
    timer->stop = CreateEventA(0, TRUE, FALSE, 0);
    timer->thread = CreateThread(0, 0, run_timer, timer, 0, &thread_id);
    if (timer->stop == 0 || timer->thread == 0) {
        if (timer->stop != 0) {
            CloseHandle(timer->stop);
        }
        timer->id = 0;
        LeaveCriticalSection(&winmm_lock);
        return 0;
    }

    UINT id = timer->id;

    LeaveCriticalSection(&winmm_lock);

    return id;
}

MMRESULT WINAPI timeKillEvent(UINT id)
{
    MMRESULT answer = TIMERR_NOCANDO;

    EnterCriticalSection(&winmm_lock);
    for (int i = 0; i < TIMERS; i++) {
        if (id != 0 && timers[i].id == id && !timers[i].killed) {
            timers[i].killed = TRUE;
            SetEvent(timers[i].stop);
            answer = TIMERR_NOERROR;
            break;
        }
    }
    LeaveCriticalSection(&winmm_lock);

    return answer;
}
