/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The critical section program. Two threads each add APP_CRITSEC_ROUNDS to
 * one counter, reading it, yielding, and writing it back one higher. Only
 * mutual exclusion keeps every addition: without it, the other thread runs
 * between a read and its write, and one of the two additions is lost.
 *
 * The section is laid out as Windows 95 lays it out (Q42SYS cs): DebugInfo
 * 4, a name of the kernel's in OwningThread that is no thread's ID, and every
 * other field 0, through every Enter and Leave. So recursion and ownership
 * are seen in what the other thread can do: the primary enters three times,
 * the worker leaves a section it does not own and then waits to enter it,
 * and gets in only at the primary's third leave. Delete clears the name, and
 * ReinitializeCriticalSection makes the section anew.
 */

#include "app_checks.h"

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                   unsigned long dwStackSize,
                                                   unsigned long(__stdcall *lpStartAddress)(void *),
                                                   void *lpParameter, unsigned long dwCreationFlags,
                                                   unsigned long *lpThreadId);
__declspec(dllimport) unsigned long __stdcall GetCurrentThreadId(void);
__declspec(dllimport) int __stdcall GetExitCodeThread(void *hThread, unsigned long *lpExitCode);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);

/* The layout of the Windows headers, which the program allocates itself. */
typedef struct
{
    void *DebugInfo;
    long LockCount;
    long RecursionCount;
    unsigned long OwningThread;
    void *LockSemaphore;
    unsigned long SpinCount;
} CRITICAL_SECTION;

__declspec(dllimport) void __stdcall InitializeCriticalSection(CRITICAL_SECTION *lpCriticalSection);
__declspec(dllimport) void __stdcall EnterCriticalSection(CRITICAL_SECTION *lpCriticalSection);
__declspec(dllimport) void __stdcall LeaveCriticalSection(CRITICAL_SECTION *lpCriticalSection);
__declspec(dllimport) void __stdcall DeleteCriticalSection(CRITICAL_SECTION *lpCriticalSection);
__declspec(dllimport) void __stdcall ReinitializeCriticalSection(
    CRITICAL_SECTION *lpCriticalSection);

#define INFINITE 0xFFFFFFFFUL
#define YIELD 0xF005UL

/* What Windows 95's InitializeCriticalSection writes in DebugInfo. */
#define SECTION_DEBUG_INFO 4UL

/* How many times the primary yields while the worker waits, so a wrong wake shows. */
#define WATCH_YIELDS 8

/*
 * Past the 512 that the kernel has room for as it boots, and past the 2,047
 * that a program's own table takes: some of them are the kernel's alone.
 */
#define MANY 2500

/* The steps of the ownership check, each thread waiting for the other's. */
#define STEP_ROUNDS_DONE 1UL
#define STEP_HELD 2UL
#define STEP_LEFT 3UL
#define STEP_WAITING 4UL
#define STEP_ENTERED 5UL

static CRITICAL_SECTION section;
static volatile unsigned long counter;
static volatile unsigned long primary_step;
static volatile unsigned long worker_step;

/* The name Initialize gave the section, which no Enter or Leave may change. */
static unsigned long name;

static void yield(void)
{
    unsigned long id = YIELD;

    __asm__ __volatile__("int $0x30" : "+a"(id) : : "ecx", "edx", "memory", "cc");
}

static void add_rounds(void)
{
    unsigned long round;

    for (round = 0; round < APP_CRITSEC_ROUNDS; round++) {
        unsigned long seen;

        EnterCriticalSection(&section);
        seen = counter;
        yield();
        counter = seen + 1;
        LeaveCriticalSection(&section);
        yield();
    }
}

/* Q42SYS init, entered2 and left: every field as Initialize left it. */
static int fields_kept(void)
{
    return section.DebugInfo == (void *) SECTION_DEBUG_INFO && section.LockCount == 0 &&
           section.RecursionCount == 0 && section.OwningThread == name &&
           section.LockSemaphore == 0 && section.SpinCount == 0;
}

static unsigned long __stdcall worker(void *argument)
{
    (void) argument;

    add_rounds();
    worker_step = STEP_ROUNDS_DONE;

    while (primary_step < STEP_HELD) {
        yield();
    }

    /* Not the owner: this changes nothing, which the wait below shows. */
    LeaveCriticalSection(&section);
    worker_step = STEP_LEFT;

    while (primary_step < STEP_LEFT) {
        yield();
    }

    worker_step = STEP_WAITING;
    EnterCriticalSection(&section);
    worker_step = STEP_ENTERED;
    LeaveCriticalSection(&section);

    return APP_CHECKS_STATUS(0);
}

/* Whether the worker stayed out for a while, the section still held. */
static int worker_kept_out(void)
{
    int i;

    for (i = 0; i < WATCH_YIELDS; i++) {
        yield();
    }

    return worker_step == STEP_WAITING;
}

static unsigned long check_ownership(void)
{
    unsigned long bits = APP_CRITSEC_RECURSION | APP_CRITSEC_NOT_OWNER | APP_CRITSEC_FIELDS;

    EnterCriticalSection(&section);
    EnterCriticalSection(&section);
    EnterCriticalSection(&section);
    if (!fields_kept()) {
        bits &= ~APP_CRITSEC_FIELDS;
    }

    primary_step = STEP_HELD;
    while (worker_step < STEP_LEFT) {
        yield();
    }

    primary_step = STEP_LEFT;
    while (worker_step < STEP_WAITING) {
        yield();
    }

    /* The worker's own leave let nothing go: three entries still hold it out. */
    if (!worker_kept_out()) {
        bits &= ~APP_CRITSEC_NOT_OWNER;
    }

    LeaveCriticalSection(&section);
    LeaveCriticalSection(&section);
    if (!worker_kept_out() || !fields_kept()) {
        bits &= ~(APP_CRITSEC_RECURSION | APP_CRITSEC_FIELDS);
    }

    LeaveCriticalSection(&section);
    while (worker_step < STEP_ENTERED) {
        yield();
    }
    if (fields_kept()) {
        bits |= APP_CRITSEC_FREED;
    }

    return bits;
}

/* Q42SYS deleted and reinit: the name goes, and Reinitialize makes the section anew. */
static unsigned long check_delete(void)
{
    unsigned long bits = 0;

    DeleteCriticalSection(&section);
    if (section.DebugInfo == 0 && section.OwningThread == 0 && section.LockCount == 0 &&
        section.RecursionCount == 0) {
        bits |= APP_CRITSEC_DELETED;
    }

    InitializeCriticalSection(&section);
    EnterCriticalSection(&section);
    ReinitializeCriticalSection(&section);
    if (section.DebugInfo == (void *) SECTION_DEBUG_INFO && section.OwningThread != 0 &&
        section.OwningThread != GetCurrentThreadId() && section.LockCount == 0) {
        bits |= APP_CRITSEC_REINITIALIZED;
    }

    /* Anew means free: one enter and one leave, and the section deletes cleanly. */
    EnterCriticalSection(&section);
    LeaveCriticalSection(&section);
    DeleteCriticalSection(&section);

    return bits;
}

/*
 * More sections at once than there is any room for beforehand, each with a
 * name of its own and each to be entered; then all of them again, in what the
 * first ones gave back.
 */
static int many_at_once(void)
{
    static CRITICAL_SECTION many[MANY];
    unsigned long round;
    unsigned long i;

    for (round = 0; round < 2; round++) {
        for (i = 0; i < MANY; i++) {
            InitializeCriticalSection(&many[i]);
            if (many[i].OwningThread == 0 ||
                (i > 0 && many[i].OwningThread == many[i - 1].OwningThread)) {
                return 0;
            }
        }
        for (i = 0; i < MANY; i++) {
            EnterCriticalSection(&many[i]);
        }
        for (i = 0; i < MANY; i++) {
            LeaveCriticalSection(&many[i]);
            DeleteCriticalSection(&many[i]);
        }
    }

    return 1;
}

void mainCRTStartup(void)
{
    unsigned long bits = 0;
    unsigned long code = 0;
    void *thread;

    section.LockCount = 0x5A5A;
    section.OwningThread = 0x5A5A;
    InitializeCriticalSection(&section);
    name = section.OwningThread;
    if (name != 0 && name != 0x5A5A && name != GetCurrentThreadId() && fields_kept()) {
        bits |= APP_CRITSEC_INITIALIZED;
    }

    thread = CreateThread(0, 0, worker, 0, 0, 0);
    if (thread == 0) {
        ExitProcess(0);
    }

    add_rounds();

    while (worker_step < STEP_ROUNDS_DONE) {
        yield();
    }

    if (counter == 2 * APP_CRITSEC_ROUNDS) {
        bits |= APP_CRITSEC_EXCLUSIVE;
    }

    bits |= check_ownership();

    if (WaitForSingleObject(thread, INFINITE) != 0 || !GetExitCodeThread(thread, &code) ||
        !APP_CHECKS_HAS_SIGNATURE(code)) {
        bits &= ~APP_CRITSEC_FREED;
    }

    bits |= check_delete();
    if (many_at_once()) {
        bits |= APP_CRITSEC_MANY;
    }

    ExitProcess(APP_CHECKS_STATUS(bits));
}
