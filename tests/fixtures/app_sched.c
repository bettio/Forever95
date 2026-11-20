/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The TG16 scheduler program. It runs as two threads: the primary one, and a
 * worker the test controller starts at the exported SchedWorker. They take
 * turns on a counter in the image's own data, each waiting for the other's
 * increment and handing the CPU on with a yield after its own, so neither can
 * get anywhere unless the two really share the memory and really alternate.
 * The timer may also take the CPU from either at any point, so a thread that
 * finds it is not its turn yet yields until it is; one that waits for longer
 * than APP_SCHED_WAIT_LIMIT yields gives up and says so.
 * Around every yield each thread checks what should have survived it: every
 * register but EAX, its stack pointer, the thread block FS reaches, and its
 * own last error. The primary thread also commits a page at an address the
 * other build of this program uses too, with its own SENTINEL in it, and
 * both threads check that it is still there after every yield, whoever ran
 * in between. The primary thread exits with its bits and the worker returns
 * its own (ADR-029).
 *
 * Two variants end the process with a thread still waiting for the CPU:
 * EXIT_EARLY has the primary thread call ExitProcess after its first turn,
 * and WORKER_FAULTS has the worker read page 0 on its first turn.
 */

#include "app_checks.h"

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);
__declspec(dllimport) void *__stdcall VirtualAlloc(void *lpAddress, unsigned long dwSize,
                                                   unsigned long flAllocationType,
                                                   unsigned long flProtect);

#define MEM_COMMIT 0x1000
#define MEM_RESERVE 0x2000
#define PAGE_READWRITE 0x04

#define YIELD 0xF005UL

/* The counter the two threads take turns on, and what each saw of the other. */
static volatile unsigned long turn;
static volatile unsigned long worker_done;
static volatile unsigned long stack_tops[2];
static volatile unsigned long *volatile page;

/*
 * The values each register is given before a yield, and what it held after:
 * EBX, ECX, EDX, ESI, EDI and EBP, then ESP either side of the gate entry.
 */
typedef struct
{
    unsigned long given[6];
    unsigned long found[6];
    unsigned long esp_before;
    unsigned long esp_after;
} YieldRecord;

/*
 * EBP is the frame pointer the compiler may be using, so the whole exchange
 * is one block of assembly that saves it itself. The record's address is
 * kept on the program's own stack across the yield, which is also how the
 * stack is shown to have come back.
 */
static void yield_recorded(YieldRecord *record)
{
    __asm__ __volatile__("pushl %%ebp\n\t"
                         "pushl %%eax\n\t"
                         "movl 0(%%eax), %%ebx\n\t"
                         "movl 4(%%eax), %%ecx\n\t"
                         "movl 8(%%eax), %%edx\n\t"
                         "movl 12(%%eax), %%esi\n\t"
                         "movl 16(%%eax), %%edi\n\t"
                         "movl 20(%%eax), %%ebp\n\t"
                         "movl %%esp, 48(%%eax)\n\t"
                         "movl %1, %%eax\n\t"
                         "int $0x30\n\t"
                         "movl (%%esp), %%eax\n\t"
                         "movl %%ebx, 24(%%eax)\n\t"
                         "movl %%ecx, 28(%%eax)\n\t"
                         "movl %%edx, 32(%%eax)\n\t"
                         "movl %%esi, 36(%%eax)\n\t"
                         "movl %%edi, 40(%%eax)\n\t"
                         "movl %%ebp, 44(%%eax)\n\t"
                         "movl %%esp, 52(%%eax)\n\t"
                         "popl %%eax\n\t"
                         "popl %%ebp"
                         : "+a"(record)
                         : "i"(YIELD)
                         : "ebx", "ecx", "edx", "esi", "edi", "memory", "cc");
}

static unsigned long block_word(unsigned long offset)
{
    unsigned long value;

    __asm__ __volatile__("movl %%fs:(%1), %0" : "=r"(value) : "r"(offset));

    return value;
}

typedef struct
{
    unsigned long bits;
    unsigned long stack_high;
    unsigned long stack_low;
} ThreadState;

static void start(ThreadState *state, unsigned long index)
{
    unsigned long here = (unsigned long) &state;

    state->stack_high = block_word(4);
    state->stack_low = block_word(8);
    stack_tops[index] = state->stack_high;

    state->bits = APP_SCHED_SHARED | APP_SCHED_REGISTERS | APP_SCHED_STACK | APP_SCHED_BLOCK |
                  APP_SCHED_LAST_ERROR | APP_SCHED_SENTINEL;

    if (here < state->stack_low || here >= state->stack_high) {
        state->bits &= ~APP_SCHED_STACK;
    }
}

static void yield(void)
{
    unsigned long id = YIELD;

    __asm__ __volatile__("int $0x30" : "+a"(id) : : "ecx", "edx", "memory", "cc");
}

/*
 * One turn: wait for the counter to reach this thread's value, bump it, and
 * yield with every register loaded with something only this thread and this
 * round would put there.
 */
static void take_turn(ThreadState *state, unsigned long index, unsigned long round)
{
    YieldRecord record;
    unsigned long seed = (index + 1) * 0x01010101UL + round * 0x00100010UL;
    unsigned long waits = 0;
    unsigned long i;

    while (turn != round * 2 + index) {
        if (++waits > APP_SCHED_WAIT_LIMIT) {
            state->bits &= ~APP_SCHED_SHARED;
            break;
        }
        yield();
    }
    turn = turn + 1;

    for (i = 0; i < 6; i++) {
        record.given[i] = seed ^ (0x11111111UL * (i + 1));
    }

    SetLastError(seed);
    yield_recorded(&record);

    for (i = 0; i < 6; i++) {
        if (record.found[i] != record.given[i]) {
            state->bits &= ~APP_SCHED_REGISTERS;
        }
    }

    if (record.esp_after != record.esp_before || record.esp_after < state->stack_low ||
        record.esp_after >= state->stack_high) {
        state->bits &= ~APP_SCHED_STACK;
    }

    if (block_word(4) != state->stack_high || block_word(8) != state->stack_low) {
        state->bits &= ~APP_SCHED_BLOCK;
    }

    if (GetLastError() != seed) {
        state->bits &= ~APP_SCHED_LAST_ERROR;
    }

    if (page != (volatile unsigned long *) APP_SCHED_ADDRESS || page[0] != SENTINEL) {
        state->bits &= ~APP_SCHED_SENTINEL;
    }
}

unsigned long __stdcall SchedWorker(void *argument)
{
    ThreadState state;
    unsigned long round;

    start(&state, 1);

    if ((unsigned long) argument == APP_SCHED_WORKER_ARGUMENT) {
        state.bits |= APP_SCHED_ARGUMENT;
    }

#ifdef WORKER_FAULTS
    {
        unsigned long value;

        __asm__ __volatile__("movl 0, %0" : "=r"(value) : : "memory");
        state.bits = value;
    }
#endif

    for (round = 0; round < APP_SCHED_ROUNDS; round++) {
        take_turn(&state, 1, round);
    }

    worker_done = 1;

    return APP_CHECKS_STATUS(state.bits);
}

void mainCRTStartup(void)
{
    ThreadState state;
    unsigned long round;

    start(&state, 0);

    /* Before the first yield, so the worker never runs without it. */
    page = VirtualAlloc((void *) APP_SCHED_ADDRESS, 4096, MEM_RESERVE | MEM_COMMIT,
                        PAGE_READWRITE);
    if (page == (volatile unsigned long *) APP_SCHED_ADDRESS) {
        page[0] = SENTINEL;
    }

    for (round = 0; round < APP_SCHED_ROUNDS; round++) {
        take_turn(&state, 0, round);

#ifdef EXIT_EARLY
        {
            /*
             * The worker's first turn can end at a tick before it records its
             * stack, which left OWN_BLOCKS out about once in ten runs; it is
             * given turns until it has.
             */
            unsigned long waits = 0;

            while (stack_tops[1] == 0 && ++waits <= APP_SCHED_WAIT_LIMIT) {
                yield();
            }
        }

        /* The worker has had one turn and is queued for its next. */
        if (stack_tops[0] != 0 && stack_tops[1] != 0 && stack_tops[0] != stack_tops[1]) {
            state.bits |= APP_SCHED_OWN_BLOCKS;
        }
        ExitProcess(APP_CHECKS_STATUS(state.bits));
#endif
    }

    /* The worker's last turn is still to come; it is next in the queue. */
    while (!worker_done) {
        yield();
    }

    if (stack_tops[0] != 0 && stack_tops[1] != 0 && stack_tops[0] != stack_tops[1]) {
        state.bits |= APP_SCHED_OWN_BLOCKS;
    }

    ExitProcess(APP_CHECKS_STATUS(state.bits));
}
