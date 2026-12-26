/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _FIBERS_H_
#define _FIBERS_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

/*
 * The threads of NetBSD's kernel, all in the component's one (ADR-697). Each
 * has a stack of its own and runs until it waits; then the next that can goes
 * on. Nothing ever interrupts one for another, which is what lets the atomic
 * operations beside this be plain ones.
 *
 * They run inside fibers_run(), which the component's loop calls on its own
 * stack and which returns once none can go on.
 */

typedef struct Fiber Fiber;

/* Fibers in the order they came: those that can go on, or those that wait for one thing. */
typedef struct
{
    Fiber *first;
    Fiber *last;
} FiberQueue;

/* A time that never comes. */
#define FIBER_FOREVER UINT64_MAX

typedef struct
{
    /* The time, in nanoseconds. */
    uint64_t (*now)(void);
    /* A stack of FIBER_STACK_SIZE bytes, or NULL, and one given back. */
    void *(*take_stack)(void);
    void (*give_stack)(void *stack);
    /* A fiber was found past the end of its stack; does not return. */
    void (*overrun)(const char *name);
} FiberHost;

/* NetBSD's own, for its threads on the i386. */
#define FIBER_STACK_SIZE 0x2000U
#define FIBER_NAME_SIZE 20U

void fibers_init(const FiberHost *host);

/**
 * @brief A new fiber, behind those that can go on already
 *
 * @param name What it is called, cut to fit; may be NULL
 * @param entry Where it starts; it ends when this returns
 * @return The fiber, or NULL with no memory for it
 */
Fiber *fiber_new(const char *name, void (*entry)(void *argument), void *argument);

/**
 * @brief The fiber running, or NULL outside fibers_run()
 */
Fiber *fiber_current(void);

/**
 * @brief A word a fiber carries for its owner
 */
void *fiber_word(const Fiber *fiber);
void fiber_set_word(Fiber *fiber, void *word);

/**
 * @brief The running fiber's word, at once: NetBSD's kernel asks for it some
 *        two hundred times a frame
 */
void *fiber_current_word(void);

/**
 * @brief Wait in a queue, or in none, until woken or until a time
 *
 * @return Whether the time came first
 */
bool fiber_wait(FiberQueue *queue, uint64_t until);

/**
 * @brief Let the one that has waited longest go on, or all of them
 *
 * @return Whether there was one
 */
bool fiber_wake_one(FiberQueue *queue);
void fiber_wake_all(FiberQueue *queue);

/**
 * @brief Go behind the others that can go on
 */
void fiber_yield(void);

/**
 * @brief Whether any other can go on
 */
bool fiber_others_ready(void);

/**
 * @brief End the running fiber
 */
__attribute__((noreturn)) void fiber_exit(void);

/**
 * @brief Wait for a fiber made to be waited for to end, and let it go
 *
 * One that nobody marked with fiber_keep() goes by itself as it ends.
 */
void fiber_keep(Fiber *fiber);
void fiber_join(Fiber *fiber);

/**
 * @brief Run the fibers until none can go on
 *
 * Those whose time has come go on too, and are looked for again and again, so
 * a long run of the others holds up no time.
 *
 * @return The earliest time one waits for, or FIBER_FOREVER
 */
uint64_t fibers_run(void);

/**
 * @brief The time as fibers_run() last saw it, a little ago inside it and just
 *        now when it returns
 *
 * To ask for the time costs a call of the kernel, more than many a use of it.
 */
uint64_t fibers_time(void);

/**
 * @brief The most of its stack any fiber has used so far, in bytes
 *
 * Reads every stack, so not for the way of a frame.
 */
uint32_t fibers_deepest_stack(void);
uint32_t fibers_count(void);

#ifdef __cplusplus
}
#endif

#endif /* _FIBERS_H_ */
