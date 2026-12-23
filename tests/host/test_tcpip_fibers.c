/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "fibers.h"
#include "host_test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef __x86_64__

/* fiber_switch.S for the processor the tests run on, which has six registers to keep. */
__asm__(".text\n"
        ".globl fiber_switch\n"
        "fiber_switch:\n"
        "    push %rbp; push %rbx; push %r12; push %r13; push %r14; push %r15\n"
        "    mov %rsp, (%rdi)\n"
        "    mov %rsi, %rsp\n"
        "    pop %r15; pop %r14; pop %r13; pop %r12; pop %rbx; pop %rbp\n"
        "    ret\n"
        ".globl fiber_prepare\n"
        "fiber_prepare:\n"
        "    movq $0, -8(%rdi)\n"
        "    mov %rsi, -16(%rdi)\n"
        "    lea -64(%rdi), %rax\n"
        "    ret\n");

static uint64_t clock_ns;
static uint32_t clock_reads;
static uint32_t stacks_out;
static uint32_t stacks_most;
static char overrun_name[32];
static char story[256];

static uint64_t now(void)
{
    clock_reads++;

    return clock_ns;
}

static void *take_stack(void)
{
    if (stacks_out == stacks_most) {
        return NULL;
    }
    stacks_out++;

    return aligned_alloc(FIBER_STACK_SIZE, FIBER_STACK_SIZE);
}

static void give_stack(void *stack)
{
    stacks_out--;
    free(stack);
}

static void overrun(const char *name)
{
    snprintf(overrun_name, sizeof(overrun_name), "%s", name);
}

static const FiberHost fiber_test_host = {now, take_stack, give_stack, overrun};

static void begin(void)
{
    clock_ns = 1000;
    clock_reads = 0;
    stacks_out = 0;
    stacks_most = 32;
    overrun_name[0] = '\0';
    story[0] = '\0';
    fibers_init(&fiber_test_host);
}

static void tell(const char *what)
{
    strncat(story, what, sizeof(story) - strlen(story) - 1U);
}

static FiberQueue door;

static void yields(void *name)
{
    for (int i = 0; i < 3; i++) {
        tell(name);
        fiber_yield();
    }
}

/* Each in turn, in the order they were made, and each stack back at the end. */
static void test_turns(void)
{
    begin();
    fiber_new("a", yields, "a");
    fiber_new("b", yields, "b");
    fiber_new("c", yields, "c");
    host_expect_u32("three of them", fibers_count(), 3);
    host_expect("nobody outside", fiber_current() == NULL);
    host_expect("no time to wait for", fibers_run() == FIBER_FOREVER);
    host_expect_string("in turn", story, "abcabcabc");
    host_expect_u32("all gone", fibers_count(), 0);
    host_expect_u32("with their stacks", stacks_out, 0);
}

static void waits(void *name)
{
    host_expect("woken, not timed out", !fiber_wait(&door, FIBER_FOREVER));
    tell(name);
}

/* The one that has waited longest first; then all the others. */
static void test_queue(void)
{
    begin();
    memset(&door, 0, sizeof(door));
    host_expect("nobody to wake", !fiber_wake_one(&door));
    fiber_new("a", waits, "a");
    fiber_new("b", waits, "b");
    fiber_new("c", waits, "c");
    fibers_run();
    host_expect_string("all wait", story, "");
    host_expect("one woken", fiber_wake_one(&door));
    fibers_run();
    host_expect_string("the first", story, "a");
    fiber_wake_all(&door);
    fibers_run();
    host_expect_string("then the others", story, "abc");
    host_expect_u32("all gone", fibers_count(), 0);
}

static void waits_for_time(void *until)
{
    uint64_t when = (uint64_t) (uintptr_t) until;
    bool timed_out = fiber_wait(&door, when);

    tell(timed_out ? "t" : "w");
    host_expect("never early", !timed_out || clock_ns >= when);
}

/* The earliest time is told; one woken before its time forgets it, one whose time came leaves the
 * queue. */
static void test_times(void)
{
    begin();
    memset(&door, 0, sizeof(door));
    fiber_new("late", waits_for_time, (void *) (uintptr_t) 5000);
    fiber_new("early", waits_for_time, (void *) (uintptr_t) 2000);
    fiber_new("later", waits_for_time, (void *) (uintptr_t) 9000);
    host_expect_u64("the earliest", fibers_run(), 2000);
    clock_ns = 1999;
    host_expect_u64("not yet", fibers_run(), 2000);
    host_expect_u64("the time it saw", fibers_time(), 1999);
    host_expect_string("nobody", story, "");
    clock_ns = 2000;
    host_expect_u64("the next", fibers_run(), 5000);
    host_expect_string("timed out", story, "t");
    fiber_wake_one(&door);
    host_expect_u64("the first in the queue was woken", fibers_run(), 9000);
    host_expect_string("woken", story, "tw");
    clock_ns = 100000;
    host_expect("none left", fibers_run() == FIBER_FOREVER);
    host_expect_string("the last timed out", story, "twt");
    host_expect("the queue is empty", !fiber_wake_one(&door));
}

static uint32_t rounds;

static void goes_on(void *unused)
{
    (void) unused;

    while (story[0] == '\0' && rounds < 100000U) {
        rounds++;
        clock_ns += 10;
        fiber_yield();
    }
}

/* One that always goes on does not keep the time of another from coming. */
static void test_time_beside_work(void)
{
    begin();
    rounds = 0;
    fiber_new("timed", waits_for_time, (void *) (uintptr_t) 2000);
    fiber_new("busy", goes_on, NULL);
    fibers_run();
    host_expect_string("its time came", story, "t");
    host_expect("not long after", rounds >= 100U && rounds < 200U);
}

static void joins(void *other)
{
    tell("j");
    fiber_join(other);
    tell("k");
}

static void ends_later(void *unused)
{
    (void) unused;

    fiber_wait(NULL, 3000);
    tell("e");
    fiber_exit();
}

/* One kept stays until it is joined, whether that comes before its end or after. */
static void test_join(void)
{
    for (int ended_first = 0; ended_first < 2; ended_first++) {
        begin();

        Fiber *kept = fiber_new("kept", ends_later, NULL);

        fiber_keep(kept);
        if (ended_first != 0) {
            fibers_run();
            clock_ns = 3000;
            fibers_run();
            host_expect_u32("ended and kept", fibers_count(), 1);
            fiber_new("joiner", joins, kept);
            fibers_run();
            host_expect_string("joined at once", story, "ejk");
        } else {
            fiber_new("joiner", joins, kept);
            fibers_run();
            host_expect_string("waits for it", story, "j");
            clock_ns = 3000;
            fibers_run();
            host_expect_string("until it ends", story, "jek");
        }
        host_expect_u32("all gone", fibers_count(), 0);
        host_expect_u32("with their stacks", stacks_out, 0);
    }
}

static void keeps_word(void *word)
{
    host_expect("none at first", fiber_word(fiber_current()) == NULL);
    fiber_set_word(fiber_current(), word);
    fiber_yield();
    host_expect("its own", fiber_word(fiber_current()) == word);
    host_expect("at once too", fiber_current_word() == word);
}

static void test_words(void)
{
    int first;
    int second;

    begin();
    fiber_new(NULL, keeps_word, &first);
    fiber_new("a name longer than there is room for", keeps_word, &second);
    fibers_run();
}

static void uses_stack(void *amount)
{
    volatile uint8_t used[FIBER_STACK_SIZE];
    uint32_t size = (uint32_t) (uintptr_t) amount;

    /* From the array's end, which is nearest the stack's top, down. */
    for (uint32_t i = 1; i <= size; i++) {
        used[FIBER_STACK_SIZE - i] = 1;
    }
    (void) used[FIBER_STACK_SIZE - 1U];
}

/* How deep the deepest went is known, and one with no room for a stack is refused. */
static void test_stacks(void)
{
    begin();
    fiber_new("shallow", uses_stack, (void *) (uintptr_t) 100);
    fibers_run();

    uint32_t shallow = fibers_deepest_stack();

    fiber_new("deep", uses_stack, (void *) (uintptr_t) 3000);
    fibers_run();

    uint32_t deep = fibers_deepest_stack();

    host_expect("the deeper one", shallow > 100U && deep > 3000U && deep < 4500U);
    host_expect_string("none overran", overrun_name, "");
    stacks_most = 0;
    host_expect("no stack, no fiber", fiber_new("none", yields, "n") == NULL);
}

static void writes_below(void *unused)
{
    uintptr_t here = (uintptr_t) &unused;

    /* The stack is on a page boundary, FIBER_STACK_SIZE long: its lowest word. */
    *(volatile uint32_t *) (here / FIBER_STACK_SIZE * FIBER_STACK_SIZE) = 0;
}

static void test_overrun(void)
{
    begin();
    /* A stack on a boundary of its own size, for the fiber to find its end by. */
    fiber_new("runs over", writes_below, NULL);
    fibers_run();
    host_expect_string("told by its name", overrun_name, "runs over");
}

void test_tcpip_fibers(void)
{
    test_turns();
    test_queue();
    test_times();
    test_time_beside_work();
    test_join();
    test_words();
    test_stacks();
    test_overrun();
}

#else

void test_tcpip_fibers(void)
{
}

#endif
