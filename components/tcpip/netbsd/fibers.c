/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "fibers.h"

#include <stddef.h>
#include <string.h>

/*
 * A stack is filled with this as it is taken. Its lowest word tells of one
 * that ran past its end, and the first word that changed how deep it went.
 */
#define STACK_MARK ((uintptr_t) 0x5AFE57ACU)
#define STACK_WORDS (FIBER_STACK_SIZE / sizeof(uintptr_t))

/* What a processor's calling convention may ask of a stack's top. */
#define STACK_ALIGNMENT 16U

/* How many fibers go on before the time is looked at again. */
#define TURNS 32U

struct Fiber
{
    /* Its stack pointer while another runs (fiber_switch.S). */
    void *stack_pointer;
    uintptr_t *stack;
    void (*entry)(void *argument);
    void *argument;
    void *word;
    /* The queue it is in, and the one behind it there. */
    FiberQueue *queue;
    Fiber *next;
    /* The time it waits for, and the next in the order of those times. */
    uint64_t until;
    Fiber *next_timed;
    bool timed;
    bool timed_out;
    /* Kept after its end for whoever waits for it. */
    bool kept;
    bool ended;
    FiberQueue joiners;
    /* Every fiber there is. */
    Fiber *next_fiber;
    char name[FIBER_NAME_SIZE];
};

/*
 * fiber_switch.S. The first saves the registers a function has to keep on the
 * stack in use, and that stack's top, and takes up another; the second gives
 * a stack that nobody has run on what the first will find there, so that
 * entry is where it goes.
 */
void fiber_switch(void **save, void *stack_pointer);
void *fiber_prepare(void *top, void (*entry)(void));

static const FiberHost *host;
static Fiber *fibers;
static Fiber *current;
static FiberQueue ready;
/* Those that wait for a time, the earliest first. */
static Fiber *timed;
/* The time when that was last looked at. */
static uint64_t seen;
/* The stack fibers_run() was called on. */
static void *outside;
/* One that has ended, whose stack goes back once nobody runs on it. */
static Fiber *leaving;
static uint32_t deepest;

void fibers_init(const FiberHost *with)
{
    host = with;
    fibers = NULL;
    current = NULL;
    ready.first = NULL;
    ready.last = NULL;
    timed = NULL;
    seen = 0;
    leaving = NULL;
    deepest = 0;
}

static void append(FiberQueue *queue, Fiber *fiber)
{
    fiber->queue = queue;
    fiber->next = NULL;
    if (queue->last != NULL) {
        queue->last->next = fiber;
    } else {
        queue->first = fiber;
    }
    queue->last = fiber;
}

static void take_out(Fiber *fiber)
{
    FiberQueue *queue = fiber->queue;
    Fiber *before = NULL;

    if (queue == NULL) {
        return;
    }
    for (Fiber *at = queue->first; at != fiber; at = at->next) {
        before = at;
    }
    if (before != NULL) {
        before->next = fiber->next;
    } else {
        queue->first = fiber->next;
    }
    if (queue->last == fiber) {
        queue->last = before;
    }
    fiber->queue = NULL;
}

static void wait_until(Fiber *fiber, uint64_t until)
{
    Fiber **place = &timed;

    while (*place != NULL && (*place)->until <= until) {
        place = &(*place)->next_timed;
    }
    fiber->until = until;
    fiber->timed = true;
    fiber->next_timed = *place;
    *place = fiber;
}

static void forget_time(Fiber *fiber)
{
    if (!fiber->timed) {
        return;
    }

    Fiber **place = &timed;

    while (*place != fiber) {
        place = &(*place)->next_timed;
    }
    *place = fiber->next_timed;
    fiber->timed = false;
}

/* Out of what it waited in, and behind those that can go on. */
static void go_on(Fiber *fiber, bool timed_out)
{
    take_out(fiber);
    forget_time(fiber);
    fiber->timed_out = timed_out;
    append(&ready, fiber);
}

static uint32_t depth_of(const Fiber *fiber)
{
    uint32_t clean = 0;

    while (clean < STACK_WORDS && fiber->stack[clean] == STACK_MARK) {
        clean++;
    }

    return FIBER_STACK_SIZE - clean * (uint32_t) sizeof(uintptr_t);
}

/* Back to fibers_run(), whose turn it is to say who goes on. */
static void leave(void)
{
    fiber_switch(&current->stack_pointer, outside);
}

static void begin(void)
{
    current->entry(current->argument);
    fiber_exit();
}

Fiber *fiber_new(const char *name, void (*entry)(void *argument), void *argument)
{
    uintptr_t *stack = host->take_stack();

    if (stack == NULL) {
        return NULL;
    }
    for (uint32_t i = 0; i < STACK_WORDS; i++) {
        stack[i] = STACK_MARK;
    }

    /* The fiber itself is at the top of its stack, which begins below it. */
    uintptr_t place = ((uintptr_t) stack + FIBER_STACK_SIZE - sizeof(Fiber)) &
                      ~(uintptr_t) (STACK_ALIGNMENT - 1U);
    Fiber *fiber = (Fiber *) place;

    memset(fiber, 0, sizeof(*fiber));
    fiber->stack = stack;
    fiber->entry = entry;
    fiber->argument = argument;
    if (name != NULL) {
        size_t length = strlen(name);

        memcpy(fiber->name, name, length < FIBER_NAME_SIZE ? length : FIBER_NAME_SIZE - 1U);
    }

    fiber->stack_pointer = fiber_prepare(fiber, begin);
    fiber->next_fiber = fibers;
    fibers = fiber;
    append(&ready, fiber);

    return fiber;
}

Fiber *fiber_current(void)
{
    return current;
}

void *fiber_word(const Fiber *fiber)
{
    return fiber->word;
}

void *fiber_current_word(void)
{
    return current->word;
}

void fiber_set_word(Fiber *fiber, void *word)
{
    fiber->word = word;
}

bool fiber_wait(FiberQueue *queue, uint64_t until)
{
    Fiber *fiber = current;

    if (queue != NULL) {
        append(queue, fiber);
    }
    if (until != FIBER_FOREVER) {
        wait_until(fiber, until);
    }
    leave();

    return fiber->timed_out;
}

bool fiber_wake_one(FiberQueue *queue)
{
    if (queue->first == NULL) {
        return false;
    }
    go_on(queue->first, false);

    return true;
}

void fiber_wake_all(FiberQueue *queue)
{
    while (fiber_wake_one(queue)) {
    }
}

void fiber_yield(void)
{
    append(&ready, current);
    leave();
}

bool fiber_others_ready(void)
{
    return ready.first != NULL;
}

/* Out of the list of all, its stack back: nobody runs on it, and nobody names it any more. */
static void discard(Fiber *fiber)
{
    Fiber **place = &fibers;
    uint32_t depth = depth_of(fiber);

    while (*place != fiber) {
        place = &(*place)->next_fiber;
    }
    *place = fiber->next_fiber;
    if (depth > deepest) {
        deepest = depth;
    }
    host->give_stack(fiber->stack);
}

__attribute__((noreturn)) void fiber_exit(void)
{
    current->ended = true;
    if (current->kept) {
        fiber_wake_all(&current->joiners);
    } else {
        leaving = current;
    }
    leave();

    __builtin_unreachable();
}

void fiber_keep(Fiber *fiber)
{
    fiber->kept = true;
}

void fiber_join(Fiber *fiber)
{
    while (!fiber->ended) {
        fiber_wait(&fiber->joiners, FIBER_FOREVER);
    }
    discard(fiber);
}

static void wake_timed_out(void)
{
    seen = host->now();

    while (timed != NULL && timed->until <= seen) {
        go_on(timed, true);
    }
}

uint64_t fibers_time(void)
{
    return seen;
}

uint64_t fibers_run(void)
{
    uint32_t turns = 0;

    for (;;) {
        if (turns == 0) {
            wake_timed_out();
            turns = TURNS;
        }
        if (ready.first == NULL) {
            if (turns == TURNS) {
                return timed != NULL ? timed->until : FIBER_FOREVER;
            }
            /* Some have run since the time was looked at. */
            turns = 0;
            continue;
        }

        turns--;
        current = ready.first;
        take_out(current);
        fiber_switch(&outside, current->stack_pointer);
        if (current->stack[0] != STACK_MARK) {
            host->overrun(current->name);
        }
        current = NULL;
        if (leaving != NULL) {
            discard(leaving);
            leaving = NULL;
        }
    }
}

uint32_t fibers_deepest_stack(void)
{
    for (const Fiber *fiber = fibers; fiber != NULL; fiber = fiber->next_fiber) {
        uint32_t depth = depth_of(fiber);

        if (depth > deepest) {
            deepest = depth;
        }
    }

    return deepest;
}

uint32_t fibers_count(void)
{
    uint32_t count = 0;

    for (const Fiber *fiber = fibers; fiber != NULL; fiber = fiber->next_fiber) {
        count++;
    }

    return count;
}
