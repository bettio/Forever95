/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Events: made with and without a name, set and reset, waited for with no
 * time, with a time that runs out and for good by threads a SetEvent lets go,
 * opened twice by name, duplicated and closed, and pulsed. Q58REG saw Windows 95 answer
 * CreateEventA with the last error 0 and a look at an unset event with 258.
 * And the calls that QueueUserAPC leaves for a thread, beside what
 * w95t.q100sync holds of them: hundreds at once, one queued by another, one
 * that ends a wait for objects and takes none of them, waits that they leave
 * alone, and those of a thread that never makes them.
 * It reports what it found in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) void *__stdcall CreateEventA(void *lpEventAttributes, int bManualReset,
                                                   int bInitialState, const char *lpName);
__declspec(dllimport) int __stdcall SetEvent(void *hEvent);
__declspec(dllimport) int __stdcall ResetEvent(void *hEvent);
__declspec(dllimport) int __stdcall PulseEvent(void *hEvent);
__declspec(dllimport) unsigned long __stdcall WaitForMultipleObjects(unsigned long nCount,
                                                                     void *const *lpHandles,
                                                                     int bWaitAll,
                                                                     unsigned long dwMilliseconds);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) unsigned long __stdcall WaitForMultipleObjectsEx(unsigned long nCount,
                                                                       void *const *lpHandles,
                                                                       int bWaitAll,
                                                                       unsigned long dwMilliseconds,
                                                                       int bAlertable);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObjectEx(void *hHandle,
                                                                    unsigned long dwMilliseconds,
                                                                    int bAlertable);
__declspec(dllimport) unsigned long __stdcall SleepEx(unsigned long dwMilliseconds, int bAlertable);
__declspec(dllimport) unsigned long __stdcall QueueUserAPC(void(__stdcall *pfnAPC)(unsigned long),
                                                           void *hThread, unsigned long dwData);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void *__stdcall GetCurrentProcess(void);
__declspec(dllimport) int __stdcall DuplicateHandle(void *hSourceProcessHandle, void *hSourceHandle,
                                                    void *hTargetProcessHandle,
                                                    void **lpTargetHandle,
                                                    unsigned long dwDesiredAccess,
                                                    int bInheritHandle, unsigned long dwOptions);
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                   unsigned long dwStackSize,
                                                   unsigned long(__stdcall *lpStartAddress)(void *),
                                                   void *lpParameter,
                                                   unsigned long dwCreationFlags,
                                                   unsigned long *lpThreadId);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) unsigned long __stdcall GetTickCount(void);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);

#define WAIT_OBJECT_0 0x00000000UL
#define WAIT_TIMEOUT 0x00000102UL
#define WAIT_IO_COMPLETION 0x000000C0UL
#define THIS_THREAD ((void *) 0xFFFFFFFEUL)
#define WAIT_FAILED 0xFFFFFFFFUL
#define INFINITE 0xFFFFFFFFUL
#define DUPLICATE_SAME_ACCESS 0x00000002UL
#define ERROR_INVALID_HANDLE 6UL
#define ERROR_ALREADY_EXISTS 183UL
#define KEPT 0xF00DUL

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

/* What each waiting thread's WaitForSingleObject answered; the main thread reads it after. */
static volatile unsigned long woken[2] = {WAIT_FAILED, WAIT_FAILED};

static unsigned long __stdcall waiter(void *argument)
{
    unsigned long *slot = (unsigned long *) argument;
    void *event = (void *) slot[0];

    woken[slot[1]] = WaitForSingleObject(event, INFINITE);

    return 0;
}

static int unnamed_right(void)
{
    void *event;
    unsigned long made_error;
    unsigned long looked;

    SetLastError(KEPT);
    CALL(event = CreateEventA(0, 1, 0, 0));
    made_error = GetLastError();
    SetLastError(KEPT);
    CALL(looked = WaitForSingleObject(event, 0));

    return event != 0 && made_error == 0 && looked == WAIT_TIMEOUT && GetLastError() == KEPT &&
           CloseHandle(event);
}

/* A manual-reset event stays set through every wait, until it is reset. */
static int manual_right(void)
{
    void *event = CreateEventA(0, 1, 0, 0);
    int set;
    int reset;
    unsigned long first;
    unsigned long second;
    unsigned long after_reset;

    CALL(set = SetEvent(event));
    CALL(first = WaitForSingleObject(event, 0));
    CALL(second = WaitForSingleObject(event, 0));
    CALL(reset = ResetEvent(event));
    CALL(after_reset = WaitForSingleObject(event, 0));

    return set && reset && first == WAIT_OBJECT_0 && second == WAIT_OBJECT_0 &&
           after_reset == WAIT_TIMEOUT && CloseHandle(event);
}

/* An automatic one made set lets one wait through, which takes the signal. */
static int automatic_right(void)
{
    void *event = CreateEventA(0, 0, 1, 0);
    unsigned long first;
    unsigned long second;
    unsigned long timed;

    CALL(first = WaitForSingleObject(event, 0));
    CALL(second = WaitForSingleObject(event, 0));
    CALL(timed = WaitForSingleObject(event, 30));

    return first == WAIT_OBJECT_0 && second == WAIT_TIMEOUT && timed == WAIT_TIMEOUT &&
           CloseHandle(event);
}

/*
 * Two threads wait for good on a manual-reset event and one SetEvent lets
 * both go; on an automatic one a SetEvent goes to the waiter, so the event is
 * not left set behind it.
 */
static int wake_right(void)
{
    void *manual = CreateEventA(0, 1, 0, 0);
    void *automatic = CreateEventA(0, 0, 0, 0);
    unsigned long first[2];
    unsigned long second[2];
    void *one;
    void *two;
    int right;

    first[0] = (unsigned long) manual;
    first[1] = 0;
    second[0] = (unsigned long) manual;
    second[1] = 1;
    one = CreateThread(0, 0, waiter, first, 0, 0);
    two = CreateThread(0, 0, waiter, second, 0, 0);
    Sleep(50);
    right = woken[0] == WAIT_FAILED && woken[1] == WAIT_FAILED;
    CALL(right = right && SetEvent(manual));
    right = right && WaitForSingleObject(one, 1000) == WAIT_OBJECT_0 &&
            WaitForSingleObject(two, 1000) == WAIT_OBJECT_0 && woken[0] == WAIT_OBJECT_0 &&
            woken[1] == WAIT_OBJECT_0 && WaitForSingleObject(manual, 0) == WAIT_OBJECT_0;
    CloseHandle(one);
    CloseHandle(two);

    woken[0] = WAIT_FAILED;
    first[0] = (unsigned long) automatic;
    one = CreateThread(0, 0, waiter, first, 0, 0);
    Sleep(50);
    right = right && woken[0] == WAIT_FAILED && SetEvent(automatic);
    right = right && WaitForSingleObject(one, 1000) == WAIT_OBJECT_0 &&
            woken[0] == WAIT_OBJECT_0 && WaitForSingleObject(automatic, 0) == WAIT_TIMEOUT;
    CloseHandle(one);

    return right && CloseHandle(manual) && CloseHandle(automatic);
}

/* A thread waiting for either of two events; the main thread reads what it was told. */
static volatile unsigned long many_woken = WAIT_FAILED;
static void *many_events[2];

static unsigned long __stdcall many_waiter(void *argument)
{
    (void) argument;
    many_woken = WaitForMultipleObjects(2, many_events, 0, INFINITE);

    return 0;
}

/*
 * A pulse lets go of the waiters there are and leaves the event reset: both
 * of a manual-reset event's, one of an automatic one's. With no waiter it is
 * lost, and a WaitForMultipleObjects waiter learns which event it was.
 */
static int pulse_right(void)
{
    void *manual = CreateEventA(0, 1, 0, 0);
    void *automatic = CreateEventA(0, 0, 0, 0);
    void *other = CreateEventA(0, 1, 0, 0);
    unsigned long first[2];
    unsigned long second[2];
    void *one;
    void *two;
    int pulsed;
    int right;

    woken[0] = woken[1] = WAIT_FAILED;
    first[0] = (unsigned long) manual;
    first[1] = 0;
    second[0] = (unsigned long) manual;
    second[1] = 1;
    one = CreateThread(0, 0, waiter, first, 0, 0);
    two = CreateThread(0, 0, waiter, second, 0, 0);
    Sleep(50);
    right = woken[0] == WAIT_FAILED && woken[1] == WAIT_FAILED;
    CALL(pulsed = PulseEvent(manual));
    right = right && pulsed && WaitForSingleObject(one, 1000) == WAIT_OBJECT_0 &&
            WaitForSingleObject(two, 1000) == WAIT_OBJECT_0 && woken[0] == WAIT_OBJECT_0 &&
            woken[1] == WAIT_OBJECT_0 && WaitForSingleObject(manual, 0) == WAIT_TIMEOUT;
    CloseHandle(one);
    CloseHandle(two);

    woken[0] = woken[1] = WAIT_FAILED;
    first[0] = (unsigned long) automatic;
    second[0] = (unsigned long) automatic;
    one = CreateThread(0, 0, waiter, first, 0, 0);
    two = CreateThread(0, 0, waiter, second, 0, 0);
    Sleep(50);
    CALL(pulsed = PulseEvent(automatic));
    Sleep(50);
    right = right && pulsed &&
            (woken[0] == WAIT_OBJECT_0) + (woken[1] == WAIT_OBJECT_0) == 1 &&
            WaitForSingleObject(automatic, 0) == WAIT_TIMEOUT;
    right = right && SetEvent(automatic) && WaitForSingleObject(one, 1000) == WAIT_OBJECT_0 &&
            WaitForSingleObject(two, 1000) == WAIT_OBJECT_0;
    CloseHandle(one);
    CloseHandle(two);

    CALL(pulsed = PulseEvent(manual));
    right = right && pulsed && WaitForSingleObject(manual, 0) == WAIT_TIMEOUT;

    many_events[0] = other;
    many_events[1] = manual;
    one = CreateThread(0, 0, many_waiter, 0, 0, 0);
    Sleep(50);
    right = right && many_woken == WAIT_FAILED;
    CALL(pulsed = PulseEvent(manual));
    right = right && pulsed && WaitForSingleObject(one, 1000) == WAIT_OBJECT_0 &&
            many_woken == WAIT_OBJECT_0 + 1;
    CloseHandle(one);

    SetLastError(KEPT);
    CALL(pulsed = PulseEvent((void *) 0x1234));
    right = right && !pulsed && GetLastError() == ERROR_INVALID_HANDLE;

    return right && CloseHandle(manual) && CloseHandle(automatic) && CloseHandle(other);
}

/* The name opens the same event, whose kind the first CreateEventA fixed. */
static int named_right(void)
{
    void *first;
    void *second;
    unsigned long first_error;
    unsigned long second_error;
    int right;

    SetLastError(KEPT);
    CALL(first = CreateEventA(0, 1, 0, "W95T_EVENT"));
    first_error = GetLastError();
    SetLastError(KEPT);
    CALL(second = CreateEventA(0, 0, 1, "W95T_EVENT"));
    second_error = GetLastError();

    right = first != 0 && second != 0 && first != second && first_error == 0 &&
            second_error == ERROR_ALREADY_EXISTS;
    right = right && WaitForSingleObject(second, 0) == WAIT_TIMEOUT && SetEvent(first) &&
            WaitForSingleObject(second, 0) == WAIT_OBJECT_0 &&
            WaitForSingleObject(second, 0) == WAIT_OBJECT_0;

    return right && CloseHandle(first) && CloseHandle(second);
}

/* A closed handle names nothing, but a duplicate keeps the event alive. */
static int close_right(void)
{
    void *event = CreateEventA(0, 1, 0, 0);
    void *copy = 0;
    int duplicated;
    int set;
    unsigned long set_error;
    unsigned long waited;

    CALL(duplicated = DuplicateHandle(GetCurrentProcess(), event, GetCurrentProcess(), &copy, 0,
                                      0, DUPLICATE_SAME_ACCESS));
    if (!duplicated || !CloseHandle(event)) {
        return 0;
    }

    SetLastError(KEPT);
    CALL(set = SetEvent(event));
    set_error = GetLastError();
    SetLastError(KEPT);
    CALL(waited = WaitForSingleObject(event, 0));

    return !set && set_error == ERROR_INVALID_HANDLE && waited == WAIT_FAILED &&
           GetLastError() == ERROR_INVALID_HANDLE && SetEvent(copy) &&
           WaitForSingleObject(copy, 0) == WAIT_OBJECT_0 && CloseHandle(copy);
}

/* More than the kernel has memory for when it starts, so that it takes some more. */
#define MANY_CALLS 300UL

static volatile unsigned long calls_made;
static volatile int calls_in_order;

static void __stdcall counted_call(unsigned long number)
{
    calls_in_order = calls_in_order && number == calls_made;
    calls_made++;
}

/* It leaves another one, which the same wait makes. */
static void __stdcall queueing_call(unsigned long number)
{
    counted_call(number);
    QueueUserAPC(counted_call, THIS_THREAD, number + 1);
}

static int calls_queued_right(void)
{
    unsigned long queued = 0;
    unsigned long answer;
    unsigned long began;
    unsigned long i;

    calls_made = 0;
    calls_in_order = 1;
    for (i = 0; i < MANY_CALLS; i++) {
        queued += QueueUserAPC(counted_call, THIS_THREAD, i) != 0;
    }
    if (queued != MANY_CALLS || SleepEx(0, 0) != 0 || calls_made != 0) {
        return 0;
    }
    CALL(answer = SleepEx(0, 1));
    if (answer != WAIT_IO_COMPLETION || calls_made != MANY_CALLS || !calls_in_order) {
        return 0;
    }

    CALL(answer = QueueUserAPC(queueing_call, THIS_THREAD, calls_made));
    began = GetTickCount();

    /* It does not sleep first: the call is there already. */
    return answer != 0 && SleepEx(1000, 1) == WAIT_IO_COMPLETION && GetTickCount() - began < 500 &&
           calls_made == MANY_CALLS + 2 && calls_in_order && SleepEx(0, 1) == WAIT_TIMEOUT;
}

static void *call_events[2];
static volatile unsigned long call_answers[3];

/* Three waits for good, which only a queued call ends: for one, for any and for all. */
static unsigned long __stdcall called_waiter(void *argument)
{
    (void) argument;
    CALL(call_answers[0] = WaitForSingleObjectEx(call_events[0], INFINITE, 1));
    CALL(call_answers[1] = WaitForMultipleObjectsEx(2, call_events, 0, INFINITE, 1));
    CALL(call_answers[2] = WaitForMultipleObjectsEx(2, call_events, 1, INFINITE, 1));

    return calls_made;
}

/* It ends with calls that no wait of its own has made. */
static unsigned long __stdcall deaf_waiter(void *argument)
{
    (void) argument;
    Sleep(50);

    return calls_made;
}

/*
 * Each call wakes the waiter, whose events are all as they were: the first is
 * automatic, and set only once the waiter has gone. A thread that has ended
 * takes no more calls, and a handle to nothing names none.
 */
static int calls_wake_right(void)
{
    void *thread;
    unsigned long id;
    unsigned long i;
    int right = 1;

    call_events[0] = CreateEventA(0, 0, 0, 0);
    call_events[1] = CreateEventA(0, 1, 0, 0);
    call_answers[0] = call_answers[1] = call_answers[2] = WAIT_FAILED;
    calls_made = 0;
    calls_in_order = 1;

    thread = CreateThread(0, 0, called_waiter, 0, 0, &id);
    Sleep(50);
    right = right && call_answers[0] == WAIT_FAILED;
    for (i = 0; i < 3; i++) {
        right = right && QueueUserAPC(counted_call, thread, i) != 0;
        Sleep(50);
        right = right && call_answers[i] == WAIT_IO_COMPLETION && calls_made == i + 1;
    }
    right = right && WaitForSingleObject(thread, 1000) == WAIT_OBJECT_0 && calls_in_order;

    SetLastError(KEPT);
    right = right && QueueUserAPC(counted_call, thread, 3) == 0 &&
            GetLastError() == ERROR_INVALID_HANDLE;
    CloseHandle(thread);
    right = right && QueueUserAPC(counted_call, thread, 3) == 0;
    SetEvent(call_events[0]);
    right = right && WaitForSingleObjectEx(call_events[0], 0, 1) == WAIT_OBJECT_0;

    thread = CreateThread(0, 0, deaf_waiter, 0, 0, &id);
    for (i = 0; i < MANY_CALLS; i++) {
        right = right && QueueUserAPC(counted_call, thread, i) != 0;
    }
    right = right && WaitForSingleObject(thread, 1000) == WAIT_OBJECT_0 && calls_made == 3;
    CloseHandle(thread);
    CloseHandle(call_events[0]);
    CloseHandle(call_events[1]);

    return right;
}

static volatile unsigned long slept;
static volatile unsigned long made_before;

/* A sleep and a wait that say nothing of calls, after a wait that allows them and gets its event. */
static unsigned long __stdcall plain_waiter(void *argument)
{
    unsigned long began;

    (void) argument;
    CALL(call_answers[0] = WaitForSingleObjectEx(call_events[0], INFINITE, 1));
    CALL(began = GetTickCount());
    CALL(Sleep(300));
    CALL(slept = GetTickCount() - began);
    CALL(call_answers[1] = WaitForSingleObject(call_events[1], INFINITE));
    made_before = calls_made;
    CALL(call_answers[2] = SleepEx(0, 1));

    return calls_made;
}

/* A call cuts neither short, and both are made once the thread waits so that it may. */
static int calls_leave_right(void)
{
    void *thread;
    unsigned long id;
    int right;

    call_events[0] = CreateEventA(0, 0, 0, 0);
    call_events[1] = CreateEventA(0, 1, 0, 0);
    call_answers[0] = call_answers[1] = call_answers[2] = WAIT_FAILED;
    calls_made = 0;
    calls_in_order = 1;

    thread = CreateThread(0, 0, plain_waiter, 0, 0, &id);
    Sleep(50);
    SetEvent(call_events[0]);
    Sleep(100);
    right = call_answers[0] == WAIT_OBJECT_0 && QueueUserAPC(counted_call, thread, 0) != 0;
    Sleep(300);
    right = right && QueueUserAPC(counted_call, thread, 1) != 0;
    Sleep(50);
    right = right && call_answers[1] == WAIT_FAILED && calls_made == 0;
    SetEvent(call_events[1]);
    right = right && WaitForSingleObject(thread, 1000) == WAIT_OBJECT_0 && slept >= 250 &&
            call_answers[1] == WAIT_OBJECT_0 && made_before == 0 &&
            call_answers[2] == WAIT_IO_COMPLETION && calls_made == 2 && calls_in_order;
    CloseHandle(thread);
    CloseHandle(call_events[0]);
    CloseHandle(call_events[1]);

    return right;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;

    if (unnamed_right()) {
        checks |= APP_EVENTS_UNNAMED;
    }
    if (manual_right()) {
        checks |= APP_EVENTS_MANUAL;
    }
    if (automatic_right()) {
        checks |= APP_EVENTS_AUTOMATIC;
    }
    if (wake_right()) {
        checks |= APP_EVENTS_WAKE;
    }
    if (named_right()) {
        checks |= APP_EVENTS_NAMED;
    }
    if (close_right()) {
        checks |= APP_EVENTS_CLOSE;
    }
    if (pulse_right()) {
        checks |= APP_EVENTS_PULSE;
    }
    if (calls_queued_right()) {
        checks |= APP_EVENTS_CALLS;
    }
    if (calls_wake_right()) {
        checks |= APP_EVENTS_CALLS_WAKE;
    }
    if (calls_leave_right()) {
        checks |= APP_EVENTS_CALLS_LEAVE;
    }
    if (stack_balanced) {
        checks |= APP_EVENTS_STACK_BALANCE;
    }

    /* One left open, for the reap to give back. */
    CreateEventA(0, 1, 0, "W95T_LEFT");

    SetLastError(0);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
