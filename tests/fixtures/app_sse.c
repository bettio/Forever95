/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The SSE registers of two threads (ADR-661). Neither gives the CPU up: each
 * spins until the other has taken its turn, so every switch is the timer's.
 * Each starts with the registers initialized, fills them with values of its
 * own and a rounding of its own, and finds them unchanged at every turn. The
 * exit code has a bit for each thing found wrong.
 *
 * The compiler never uses the registers itself, at -march=i386. The two
 * functions that do are named as tools/audit_i386.py allows them.
 */

#include "app_support.h"

typedef unsigned long(__stdcall *ThreadStart)(void *parameter);

__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                   unsigned long dwStackSize,
                                                   ThreadStart lpStartAddress, void *lpParameter,
                                                   unsigned long dwCreationFlags,
                                                   unsigned long *lpThreadId);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);

#define INFINITE 0xFFFFFFFFUL

#define ROUNDS 10UL

#define WRONG_START 1UL
#define WRONG_REGISTERS 2UL
#define WRONG_CONTROL 4UL
#define WRONG_THREAD 8UL

/* MXCSR as a reset leaves it, every exception masked, and its two directed roundings. */
#define CONTROL_AFTER_RESET 0x1F80UL
#define CONTROL_ROUND_DOWN 0x2000UL
#define CONTROL_ROUND_UP 0x4000UL

typedef struct
{
    unsigned long words[8][4];
    unsigned long control;
} SseState;

static volatile unsigned long turn;
static volatile unsigned long worker_wrong;

__attribute__((noinline)) static void cpu_sse_set(const SseState *state)
{
    __asm__ __volatile__("movups 0(%0), %%xmm0\n\t"
                         "movups 16(%0), %%xmm1\n\t"
                         "movups 32(%0), %%xmm2\n\t"
                         "movups 48(%0), %%xmm3\n\t"
                         "movups 64(%0), %%xmm4\n\t"
                         "movups 80(%0), %%xmm5\n\t"
                         "movups 96(%0), %%xmm6\n\t"
                         "movups 112(%0), %%xmm7\n\t"
                         "ldmxcsr 128(%0)"
                         :
                         : "r"(state)
                         : "memory");
}

__attribute__((noinline)) static void cpu_sse_get(SseState *state)
{
    __asm__ __volatile__("movups %%xmm0, 0(%0)\n\t"
                         "movups %%xmm1, 16(%0)\n\t"
                         "movups %%xmm2, 32(%0)\n\t"
                         "movups %%xmm3, 48(%0)\n\t"
                         "movups %%xmm4, 64(%0)\n\t"
                         "movups %%xmm5, 80(%0)\n\t"
                         "movups %%xmm6, 96(%0)\n\t"
                         "movups %%xmm7, 112(%0)\n\t"
                         "stmxcsr 128(%0)"
                         :
                         : "r"(state)
                         : "memory");
}

/* Every word of every register different, and different for each thread. */
static void fill(SseState *state, unsigned long base, unsigned long control)
{
    unsigned long i;

    for (i = 0; i < 32; i++) {
        state->words[i / 4][i % 4] = base == 0 ? 0 : base + i;
    }
    state->control = control;
}

static unsigned long compare(const SseState *expected)
{
    SseState found;
    unsigned long wrong = 0;

    cpu_sse_get(&found);
    if (!app_bytes_equal(found.words, expected->words, sizeof(found.words))) {
        wrong |= WRONG_REGISTERS;
    }
    if (found.control != expected->control) {
        wrong |= WRONG_CONTROL;
    }

    return wrong;
}

static unsigned long check_start(void)
{
    SseState initial;

    fill(&initial, 0, CONTROL_AFTER_RESET);

    return compare(&initial) != 0 ? WRONG_START : 0;
}

static unsigned long take_turns(unsigned long index, const SseState *own)
{
    unsigned long wrong = 0;
    unsigned long round;

    for (round = 0; round < ROUNDS; round++) {
        while (turn != round * 2 + index) {
        }
        wrong |= compare(own);
        turn++;
    }

    return wrong;
}

static unsigned long __stdcall worker(void *parameter)
{
    SseState own;
    unsigned long wrong = check_start();

    (void) parameter;
    fill(&own, 0xB0000000UL, CONTROL_AFTER_RESET | CONTROL_ROUND_DOWN);
    cpu_sse_set(&own);
    worker_wrong = wrong | take_turns(1, &own);

    return 0;
}

static void write_text(const char *text)
{
    unsigned long written;

    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), text, app_strlen(text), &written, 0);
}

void mainCRTStartup(void)
{
    SseState own;
    unsigned long tid;
    unsigned long wrong = check_start();
    void *thread;

    /* Its own values are in the registers before the other thread starts. */
    fill(&own, 0xA0000000UL, CONTROL_AFTER_RESET | CONTROL_ROUND_UP);
    cpu_sse_set(&own);

    thread = CreateThread(0, 0, worker, 0, 0, &tid);
    if (thread == 0) {
        ExitProcess(WRONG_THREAD);
    }
    wrong |= take_turns(0, &own);
    WaitForSingleObject(thread, INFINITE);
    wrong |= worker_wrong;

    write_text(wrong == 0 ? "SSE=kept\r\n" : "SSE=wrong\r\n");
    ExitProcess(wrong);
}
