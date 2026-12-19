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
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);

#define WAIT_OBJECT_0 0x00000000UL
#define WAIT_TIMEOUT 0x00000102UL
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
    if (stack_balanced) {
        checks |= APP_EVENTS_STACK_BALANCE;
    }

    /* One left open, for the reap to give back. */
    CreateEventA(0, 1, 0, "W95T_LEFT");

    SetLastError(0);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
