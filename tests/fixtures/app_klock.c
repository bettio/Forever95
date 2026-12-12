/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Threads that find the kernel lock held wait for it, first come first
 * served, and the one holding it goes on meanwhile (ADR-350). The timer is
 * masked for the run, so every switch is one the threads make.
 *
 * First, the primary thread is switched away inside the kernel three times
 * by the kernel probe; each switch runs the next of three workers, whose
 * first call finds the lock held. A fourth worker, queued behind them, runs
 * only after the three. Each probe answers when its body began and ended,
 * which shows the bodies one at a time and in the order the workers came.
 *
 * Then two workers fault, each on a page of its own, while the primary
 * thread holds the lock: each fault's address has to be the one its own
 * handler is told, although the other thread faulted before the first's
 * fault was served.
 */

#include "app_checks.h"

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                   unsigned long dwStackSize,
                                                   unsigned long(__stdcall *lpStartAddress)(void *),
                                                   void *lpParameter, unsigned long dwCreationFlags,
                                                   unsigned long *lpThreadId);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) void *__stdcall VirtualAlloc(void *lpAddress, unsigned long dwSize,
                                                   unsigned long flAllocationType,
                                                   unsigned long flProtect);

#define INFINITE 0xFFFFFFFFUL
#define MEM_RESERVE 0x2000UL
#define PAGE_NOACCESS 0x01UL
#define CONTINUE_EXECUTION 0

#define KERNEL_PROBE 0xF050UL
#define PROBE_PLAIN 0UL

/* The primary thread's probe, then the four workers'. */
#define SPANS 5U
#define WAITERS 3U

/* The two faulting workers, after the four. */
#define FAULTERS 2U

typedef struct
{
    unsigned long ExceptionCode;
    unsigned long ExceptionFlags;
    void *ExceptionRecord;
    void *ExceptionAddress;
    unsigned long NumberParameters;
    unsigned long ExceptionInformation[15];
} EXCEPTION_RECORD;

/* Only EIP is written: Windows 95's CONTEXT up to it. */
typedef struct
{
    unsigned long ContextFlags;
    unsigned char rest[0xB4];
    unsigned long Eip;
} CONTEXT;

typedef struct Frame
{
    struct Frame *next;
    void *handler;
} Frame;

/* A faulting worker's SEH frame, and what its handler was told. */
typedef struct
{
    Frame frame;
    unsigned long seen;
} Faulter;

typedef struct
{
    unsigned long start;
    unsigned long end;
} Span;

static Span spans[SPANS];
static volatile unsigned char *pages[FAULTERS];
static volatile unsigned long seen[FAULTERS];

static Span probe(unsigned long turns)
{
    unsigned long answer = KERNEL_PROBE;
    Span span;

    span.start = turns;
    span.end = PROBE_PLAIN;
    __asm__ __volatile__("int $0x30"
                         : "+a"(answer), "+c"(span.start), "+d"(span.end)
                         :
                         : "memory", "cc");

    return span;
}

static unsigned long __stdcall prober(void *argument)
{
    spans[(unsigned long) argument] = probe(0);

    return 0;
}

static unsigned long __cdecl noting_handler(EXCEPTION_RECORD *record, Frame *frame,
                                            CONTEXT *context, void *dispatcher)
{
    (void) dispatcher;

    ((Faulter *) frame)->seen = record->ExceptionInformation[1];
    /* movb (%eax), %cl: two bytes. */
    context->Eip += 2;

    return CONTINUE_EXECUTION;
}

static unsigned long __stdcall faulter(void *argument)
{
    unsigned long index = (unsigned long) argument;
    Faulter faulting;

    faulting.frame.handler = noting_handler;
    faulting.seen = 0;
    __asm__ __volatile__("movl %%fs:0, %0" : "=r"(faulting.frame.next));
    __asm__ __volatile__("movl %0, %%fs:0" : : "r"(&faulting.frame) : "memory");
    __asm__ __volatile__("movb (%%eax), %%cl" : : "a"(pages[index]) : "ecx", "memory");
    __asm__ __volatile__("movl %0, %%fs:0" : : "r"(faulting.frame.next) : "memory");

    seen[index] = faulting.seen;

    return 0;
}

static int ordered(unsigned long first, unsigned long last)
{
    unsigned long i;

    for (i = first; i < last; i++) {
        if (spans[i].end >= spans[i + 1].start) {
            return 0;
        }
    }

    return 1;
}

void mainCRTStartup(void)
{
    unsigned long bits = 0;
    unsigned long i;
    void *workers[SPANS - 1];
    void *faulters[FAULTERS];

    for (i = 1; i < SPANS; i++) {
        workers[i - 1] = CreateThread(0, 0, prober, (void *) i, 0, 0);
    }

    /* Each turn runs the next worker, which finds the lock held and lends the CPU back. */
    spans[0] = probe(WAITERS);

    for (i = 0; i < SPANS - 1; i++) {
        WaitForSingleObject(workers[i], INFINITE);
    }

    /* Each body after the one before it, the primary thread's first: one at a time. */
    if (ordered(0, WAITERS)) {
        bits |= APP_KLOCK_EXCLUSIVE;
    }
    if (spans[1].start < spans[2].start && spans[2].start < spans[3].start) {
        bits |= APP_KLOCK_FIFO;
    }
    /* The fourth was queued first, but the lock went round the three waiting for it. */
    if (spans[3].end < spans[4].start) {
        bits |= APP_KLOCK_HANDOFF_FIRST;
    }

    for (i = 0; i < FAULTERS; i++) {
        pages[i] = (volatile unsigned char *) VirtualAlloc(0, 4096, MEM_RESERVE, PAGE_NOACCESS);
        faulters[i] = CreateThread(0, 0, faulter, (void *) i, 0, 0);
    }
    (void) probe(FAULTERS);
    for (i = 0; i < FAULTERS; i++) {
        WaitForSingleObject(faulters[i], INFINITE);
    }
    if (pages[0] != 0 && pages[1] != 0 && seen[0] == (unsigned long) pages[0] &&
        seen[1] == (unsigned long) pages[1]) {
        bits |= APP_KLOCK_FAULT_ADDRESS;
    }

    ExitProcess(APP_CHECKS_STATUS(bits));
}
