/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The TG17 preemption program. Its primary thread and a worker the test
 * controller starts at the exported SchedWorker each spin in a loop that
 * never calls the kernel, bumping a counter of its own. Each stops only once
 * both counters have reached APP_SPIN_COUNT and it has seen the other's
 * counter move APP_SPIN_TURNS times while it was spinning itself. Neither
 * ever gives the CPU up, so without a timer taking it from them the first to
 * run would spin for good.
 *
 * On every pass the loop checks what a preemption must leave alone: six
 * registers holding values only this thread uses, the stack limits in the
 * thread block FS reaches, and the sentinel its process keeps at
 * APP_SCHED_ADDRESS, which another process's threads keep at the same address.
 */

#include "app_checks.h"

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall VirtualAlloc(void *lpAddress, unsigned long dwSize,
                                                   unsigned long flAllocationType,
                                                   unsigned long flProtect);

#define MEM_COMMIT 0x1000
#define MEM_RESERVE 0x2000
#define PAGE_READWRITE 0x04

#define TICKS 0xF007UL

static volatile unsigned long counts[2];
static volatile unsigned long satisfied[2];
static volatile unsigned long sentinel_ready;
static volatile unsigned long worker_done;

static unsigned long ticks(void)
{
    unsigned long count = TICKS;

    __asm__ __volatile__("int $0x30" : "+a"(count) : : "ecx", "edx", "memory", "cc");

    return count;
}

/*
 * The worker says it is done before its return reaches the kernel, and a
 * quantum can end in between. Two ticks spun here give it turns enough to
 * return, before the process ends under it.
 */
static void let_worker_end(void)
{
    unsigned long start = ticks();

    while (ticks() - start < 2) {
    }
}

/*
 * What the loop reads and writes, at offsets the assembly knows: the six
 * register values, the two thread block words, the two counters, what the
 * other's counter last read, how often it moved, and whether anything was
 * ever found wrong.
 */
typedef struct
{
    unsigned long given[6];
    unsigned long block_high;
    unsigned long block_low;
    volatile unsigned long *own;
    volatile unsigned long *other;
    unsigned long last_other;
    unsigned long turns;
    unsigned long wrong;
} SpinState;

static unsigned long block_word(unsigned long offset)
{
    unsigned long value;

    __asm__ __volatile__("movl %%fs:(%1), %0" : "=r"(value) : "r"(offset));

    return value;
}

/*
 * EBP is the frame pointer the compiler may be using, so the whole loop is one
 * block of assembly that saves it itself, with the state's address on the
 * program's own stack.
 */
static void spin(SpinState *state)
{
    __asm__ __volatile__("pushl %%ebp\n\t"
                         "pushl %%eax\n\t"
                         "movl 0(%%eax), %%ebx\n\t"
                         "movl 4(%%eax), %%ecx\n\t"
                         "movl 8(%%eax), %%edx\n\t"
                         "movl 12(%%eax), %%esi\n\t"
                         "movl 16(%%eax), %%edi\n\t"
                         "movl 20(%%eax), %%ebp\n"
                         "1:\n\t"
                         "movl (%%esp), %%eax\n\t"
                         "cmpl 0(%%eax), %%ebx\n\t"
                         "jne 9f\n\t"
                         "cmpl 4(%%eax), %%ecx\n\t"
                         "jne 9f\n\t"
                         "cmpl 8(%%eax), %%edx\n\t"
                         "jne 9f\n\t"
                         "cmpl 12(%%eax), %%esi\n\t"
                         "jne 9f\n\t"
                         "cmpl 16(%%eax), %%edi\n\t"
                         "jne 9f\n\t"
                         "cmpl 20(%%eax), %%ebp\n\t"
                         "jne 9f\n\t"
                         "cmpl %[sentinel], %[page]\n\t"
                         "jne 9f\n\t"
                         /* The thread block's stack limits, through FS. */
                         "pushl %%ebx\n\t"
                         "movl %%fs:4, %%ebx\n\t"
                         "cmpl 24(%%eax), %%ebx\n\t"
                         "popl %%ebx\n\t"
                         "jne 9f\n\t"
                         "pushl %%ebx\n\t"
                         "movl %%fs:8, %%ebx\n\t"
                         "cmpl 28(%%eax), %%ebx\n\t"
                         "popl %%ebx\n\t"
                         "jne 9f\n\t"
                         /* Bump this thread's counter; note whether the other's moved. */
                         "pushl %%ebx\n\t"
                         "movl 32(%%eax), %%ebx\n\t"
                         "incl (%%ebx)\n\t"
                         "movl 36(%%eax), %%ebx\n\t"
                         "movl (%%ebx), %%ebx\n\t"
                         "cmpl 40(%%eax), %%ebx\n\t"
                         "je 2f\n\t"
                         "movl %%ebx, 40(%%eax)\n\t"
                         "incl 44(%%eax)\n"
                         "2:\n\t"
                         "cmpl %[count], %%ebx\n\t"
                         "popl %%ebx\n\t"
                         "jb 1b\n\t"
                         "pushl %%ebx\n\t"
                         "movl 32(%%eax), %%ebx\n\t"
                         "movl (%%ebx), %%ebx\n\t"
                         "cmpl %[count], %%ebx\n\t"
                         "popl %%ebx\n\t"
                         "jb 1b\n\t"
                         "cmpl %[turns], 44(%%eax)\n\t"
                         "jb 1b\n\t"
                         "jmp 8f\n"
                         "9:\n\t"
                         "movl (%%esp), %%eax\n\t"
                         "movl $1, 48(%%eax)\n"
                         "8:\n\t"
                         "popl %%eax\n\t"
                         "popl %%ebp"
                         : "+a"(state)
                         : [sentinel] "i"(SENTINEL), [page] "m"(*(volatile unsigned long *) APP_SCHED_ADDRESS),
                           [count] "i"(APP_SPIN_COUNT), [turns] "i"(APP_SPIN_TURNS)
                         : "ebx", "ecx", "edx", "esi", "edi", "memory", "cc");
}

static unsigned long run(unsigned long index)
{
    SpinState state;
    unsigned long seed = (index + 1) * 0x01010101UL;
    unsigned long bits = 0;
    unsigned long i;

    for (i = 0; i < 6; i++) {
        state.given[i] = seed ^ (0x11111111UL * (i + 1));
    }
    state.block_high = block_word(4);
    state.block_low = block_word(8);
    state.own = &counts[index];
    state.other = &counts[1 - index];
    state.last_other = counts[1 - index];
    state.turns = 0;
    state.wrong = 0;

    spin(&state);

    /*
     * The other thread may still need to see this one's counter move, so it
     * keeps moving until both are satisfied. Each has a flag of its own: a
     * shared count could lose an increment to a preemption.
     */
    satisfied[index] = 1;
    while (!satisfied[1 - index]) {
        counts[index] = counts[index] + 1;
    }

    if (!state.wrong) {
        bits |= APP_SPIN_REGISTERS | APP_SPIN_BLOCK | APP_SPIN_SENTINEL;
        if (counts[0] >= APP_SPIN_COUNT && counts[1] >= APP_SPIN_COUNT &&
            state.turns >= APP_SPIN_TURNS) {
            bits |= APP_SPIN_PROGRESS;
        }
    }

    return bits;
}

unsigned long __stdcall SchedWorker(void *argument)
{
    unsigned long bits;

    /* The primary thread may not have run at all yet: the page must be there first. */
    while (!sentinel_ready) {
    }

    bits = run(1);

    if ((unsigned long) argument == APP_SCHED_WORKER_ARGUMENT) {
        bits |= APP_SPIN_ARGUMENT;
    }

    worker_done = 1;

    return APP_CHECKS_STATUS(bits);
}

void mainCRTStartup(void)
{
    volatile unsigned long *page;
    unsigned long bits;

    page = VirtualAlloc((void *) APP_SCHED_ADDRESS, 4096, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    if (page != (volatile unsigned long *) APP_SCHED_ADDRESS) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    page[0] = SENTINEL;
    sentinel_ready = 1;

    bits = run(0);

    while (!worker_done) {
    }
    let_worker_end();

    ExitProcess(APP_CHECKS_STATUS(bits));
}
