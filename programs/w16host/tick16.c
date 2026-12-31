/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * MMSYSTEM's timers for 16-bit programs, over WINMM.DLL's (run.w16_ticks).
 * WINMM's thread counts how often each was due, and the program's calls its
 * function as often (late16.c).
 */

#include "w16_win32.h"

#define TIME_PERIODIC 0x0001U
#define TIMERR_NOCANDO 97U

typedef struct Tick Tick;

struct Tick
{
    /* First, so that a late call is its timer. */
    W16Late late;
    Tick *next;
    /* The program's number for it, 0 for one that is over and may be another; and WINMM's. */
    uint16_t id;
    UINT id32;
    uint32_t proc;
    DWORD user;
    bool repeats;
    /* How often it was due and the program has not heard of. */
    uint32_t due;
};

typedef void(WINAPI *TickProcedure)(UINT id, UINT message, DWORD user, DWORD first, DWORD second);
typedef UINT(WINAPI *SetProcedure)(UINT delay, UINT resolution, TickProcedure procedure, DWORD user,
                                   UINT flags);
typedef UINT(WINAPI *KillProcedure)(UINT id);

/* Both are the lock's (late16.c). */
static Tick *ticks;
static uint16_t last_id;

/* On WINMM's thread. */
static void WINAPI tick_due(UINT id, UINT message, DWORD user, DWORD first, DWORD second)
{
    Tick *tick = (Tick *) user;
    bool known;

    (void) message;
    (void) first;
    (void) second;
    w16_late_lock();
    known = tick->id != 0 && tick->id32 == id;
    if (known) {
        tick->due++;
    }
    w16_late_unlock();
    if (known) {
        w16_late_ask(&tick->late);
    }
}

/* On the program's: its function called for each time, until it kills the timer. */
static void make_ticks(W16Host *host, const GuestRegs *stack, W16Late *late)
{
    Tick *tick = (Tick *) late;

    for (;;) {
        Tick now;

        w16_late_lock();
        now = *tick;
        if (tick->id != 0 && tick->due != 0) {
            tick->due--;
        }
        w16_late_unlock();
        if (now.id == 0 || now.due == 0) {
            return;
        }

        const W16Callback callback = w16_callback(host, stack, now.proc, 0);
        const uint16_t words[8] = {now.id, 0, (uint16_t) (now.user >> 16), (uint16_t) now.user};

        (void) w16_call_back(&callback, words, 8);
        if (!now.repeats) {
            w16_late_lock();
            if (tick->id == now.id) {
                tick->id = 0;
            }
            w16_late_unlock();
        }
    }
}

static Tick *tick_of(uint16_t id)
{
    Tick *tick = ticks;

    while (tick != NULL && tick->id != id) {
        tick = tick->next;
    }

    return tick;
}

/* A timer that is over, or a new one. */
static Tick *free_tick(void)
{
    Tick *tick = tick_of(0);

    if (tick == NULL) {
        tick = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*tick));
        if (tick != NULL) {
            tick->late.make = make_ticks;
            tick->next = ticks;
            ticks = tick;
        }
    }

    return tick;
}

/* timeSetEvent(uDelay, uResolution, lpFunction, dwUser, uFlags): the timer's number, or 0. */
cpu_next_t mm16_timeSetEvent(W16Host *host, GuestRegs *regs)
{
    const SetProcedure set = (SetProcedure) w16_winmm_call("timeSetEvent");
    uint16_t flags = w16_arg16(host, regs, 0);
    uint16_t id = 0;

    if (set != NULL && w16_late_ready(host)) {
        w16_late_lock();

        Tick *tick = free_tick();

        if (tick != NULL) {
            do {
                last_id++;
            } while (last_id == 0 || tick_of(last_id) != NULL);
            tick->due = 0;
            tick->user = w16_arg32(host, regs, 2);
            tick->proc = w16_arg32(host, regs, 6);
            tick->repeats = (flags & TIME_PERIODIC) != 0;
            tick->id32 = set(w16_arg16(host, regs, 12), w16_arg16(host, regs, 10), tick_due,
                             (DWORD) tick, flags & TIME_PERIODIC);
            tick->id = tick->id32 != 0 ? last_id : 0U;
            id = tick->id;
        }
        w16_late_unlock();
    }
    w16_set_ax(regs, id);

    return CpuGoOn;
}

/* timeKillEvent(uTimerID): no call of its function follows. */
cpu_next_t mm16_timeKillEvent(W16Host *host, GuestRegs *regs)
{
    const KillProcedure kill = (KillProcedure) w16_winmm_call("timeKillEvent");
    uint16_t id = w16_arg16(host, regs, 0);
    uint16_t answer = TIMERR_NOCANDO;

    if (kill != NULL && id != 0 && w16_late_ready(host)) {
        w16_late_lock();

        Tick *tick = tick_of(id);

        if (tick != NULL) {
            (void) kill(tick->id32);
            tick->id = 0;
            answer = 0;
        }
        w16_late_unlock();
    }
    w16_set_ax(regs, answer);

    return CpuGoOn;
}
