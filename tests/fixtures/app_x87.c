/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The TG17 x87 program. Its primary thread and a worker the test controller
 * starts at the exported SchedWorker each put the x87 in a state only that
 * thread would: a rounding mode and a precision of its own, and three values
 * of its own left on the register stack. They take turns on a shared counter,
 * and after every switch each checks that its control word, its stack top
 * and its three values are still exactly its own, and that a FISTP of 2.5
 * still rounds its own way: 3 rounding up, 2 rounding down. Each also checks
 * that it started from an initialized unit, not from the other's state.
 *
 * Nothing in here is C floating point, so the compiler never touches the x87
 * on its own: every x87 instruction is in the assembly below, and values are
 * compared as the bit patterns of doubles.
 *
 * Built plain, a thread hands the CPU on with a yield. Built with PREEMPT, it
 * never yields and only spins until the other has taken its turn, so it gets
 * anywhere only if the timer takes the CPU away from it.
 */

#include "app_checks.h"

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);

#define YIELD 0xF005UL

/* FNINIT's stack: nothing in any register, and no exception or condition flags. */
#define TAG_WORD_EMPTY 0xFFFFUL
#define CONTROL_PRECISION_AND_ROUNDING 0x0F00UL
#define CONTROL_AFTER_INIT 0x0300UL

/* Three values pushed, so the stack top has moved down from 0 to 5. */
#define STACK_TOP_AFTER_PUSHES 5UL
#define STATUS_TOP(status) (((status) >> 11) & 7UL)

/* Double bit patterns, low word first. */
static const unsigned long two_and_a_half[2] = {0, 0x40040000UL};

typedef struct
{
    /* Round up with 53-bit precision, or round down with 24-bit. */
    unsigned short control;
    long rounded;

    /* What is pushed, first to last; the last is ST(0). */
    unsigned long pushed[3][2];
} X87Profile;

static const X87Profile profiles[2] = {
    {0x0A7F, 3, {{0, 0x3FF00000UL}, {0, 0x40080000UL}, {0, 0x40260000UL}}},
    {0x047F, 2, {{0, 0x00000000UL}, {0, 0x40140000UL}, {0, 0x401C0000UL}}},
};

#define TICKS 0xF007UL

static volatile unsigned long turn;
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

static void hand_over(void)
{
#ifndef PREEMPT
    unsigned long id = YIELD;

    __asm__ __volatile__("int $0x30" : "+a"(id) : : "ecx", "edx", "memory", "cc");
#endif
}

/* FNSTENV masks every exception afterwards, so it is only used where that cannot matter. */
static void read_environment(unsigned long environment[7])
{
    __asm__ __volatile__("fnstenv (%0)" : : "r"(environment) : "memory");
}

static unsigned long control_word(void)
{
    unsigned short control;

    __asm__ __volatile__("fnstcw %0" : "=m"(control));

    return control;
}

static unsigned long status_word(void)
{
    unsigned short status;

    __asm__ __volatile__("fnstsw %0" : "=m"(status));

    return status;
}

static void set_up(const X87Profile *profile)
{
    __asm__ __volatile__("fldcw (%0)\n\t"
                         "fldl 0(%1)\n\t"
                         "fldl 8(%1)\n\t"
                         "fldl 16(%1)"
                         :
                         : "r"(&profile->control), "r"(profile->pushed)
                         : "memory");
}

/* ST(0), ST(1) and ST(2), stored as doubles without disturbing the stack. */
static void read_stack(unsigned long values[3][2])
{
    __asm__ __volatile__("fstl 0(%0)\n\t"
                         "fld %%st(1)\n\t"
                         "fstpl 8(%0)\n\t"
                         "fld %%st(2)\n\t"
                         "fstpl 16(%0)"
                         :
                         : "r"(values)
                         : "memory");
}

static long round_two_and_a_half(void)
{
    long rounded;

    __asm__ __volatile__("fldl (%1)\n\t"
                         "fistpl %0"
                         : "=m"(rounded)
                         : "r"(two_and_a_half)
                         : "memory");

    return rounded;
}

static void empty_stack(void)
{
    __asm__ __volatile__("fstp %%st(0)\n\t"
                         "fstp %%st(0)\n\t"
                         "fstp %%st(0)" : : : "memory");
}

static unsigned long check_start(unsigned long index)
{
    unsigned long environment[7];
    unsigned long bits = 0;

    read_environment(environment);

    if ((environment[2] & 0xFFFF) == TAG_WORD_EMPTY && (environment[1] & 0xFFFF) == 0 &&
        (environment[0] & CONTROL_PRECISION_AND_ROUNDING) == CONTROL_AFTER_INIT) {
        bits |= APP_X87_CLEAN_START;
    }

    set_up(&profiles[index]);

    return bits | APP_X87_CONTROL | APP_X87_STACK | APP_X87_ROUNDING;
}

static unsigned long check_state(unsigned long index, unsigned long bits)
{
    const X87Profile *profile = &profiles[index];
    unsigned long values[3][2];
    unsigned long i;

    if (control_word() != profile->control) {
        bits &= ~APP_X87_CONTROL;
    }

    if (STATUS_TOP(status_word()) != STACK_TOP_AFTER_PUSHES) {
        bits &= ~APP_X87_STACK;
    }

    read_stack(values);
    for (i = 0; i < 3; i++) {
        if (values[i][0] != profile->pushed[2 - i][0] ||
            values[i][1] != profile->pushed[2 - i][1]) {
            bits &= ~APP_X87_STACK;
        }
    }

    if (round_two_and_a_half() != profile->rounded) {
        bits &= ~APP_X87_ROUNDING;
    }

    return bits;
}

/* Wait for this thread's turn, check what the switches left, and pass the turn on. */
static unsigned long take_turns(unsigned long index, unsigned long bits)
{
    unsigned long round;

    for (round = 0; round < APP_X87_ROUNDS; round++) {
        while (turn != round * 2 + index) {
            hand_over();
        }

        bits = check_state(index, bits);
        turn = turn + 1;
        hand_over();
        bits = check_state(index, bits);
    }

    return bits;
}

static unsigned long finish(unsigned long bits)
{
    unsigned long environment[7];

    empty_stack();
    read_environment(environment);

    if ((environment[2] & 0xFFFF) == TAG_WORD_EMPTY) {
        bits |= APP_X87_EMPTIED;
    }

    return bits;
}

unsigned long __stdcall SchedWorker(void *argument)
{
    unsigned long bits = check_start(1);

    if ((unsigned long) argument == APP_SCHED_WORKER_ARGUMENT) {
        bits |= APP_X87_ARGUMENT;
    }

    bits = finish(take_turns(1, bits));
    worker_done = 1;

    return APP_CHECKS_STATUS(bits);
}

void mainCRTStartup(void)
{
    unsigned long bits = check_start(0);

    bits = finish(take_turns(0, bits));

    while (!worker_done) {
        hand_over();
    }
    let_worker_end();

    ExitProcess(APP_CHECKS_STATUS(bits));
}
