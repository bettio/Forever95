/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The locks under NetBSD's kernel (components/tcpip/netbsd/rumpuser_locks.c),
 * with a processor of the test's own in the place of the kernel's: a fiber
 * that waited without giving it up would keep all the others from going on.
 */

#include "fibers.h"
#include "host.h"
#include "host_test.h"
#include "net_heap.h"
#include "netbsd_layer.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>

#include <rump/rumpuser.h>

#ifdef __x86_64__

#define HEAP_LIMIT 0x100000U
/* How deeply the kernel's big lock is said to be held. */
#define DEPTH 3

static uint64_t clock_ns;
static char story[64];
static const char *ended;

static const Fiber *processor;
static FiberQueue processor_wanted;

int netbsd_let_go(void *interlock)
{
    (void) interlock;

    host_expect("given up by the one that has it", processor == fiber_current());
    processor = NULL;
    fiber_wake_one(&processor_wanted);

    return DEPTH;
}

void netbsd_take_back(int locks, void *interlock)
{
    (void) interlock;

    host_expect_u32("the big lock as deep as before", (uint32_t) locks, DEPTH);
    while (processor != NULL) {
        fiber_wait(&processor_wanted, FIBER_FOREVER);
    }
    processor = fiber_current();
}

struct lwp *rumpuser_curlwp(void)
{
    return fiber_word(fiber_current());
}

uint64_t host_time(void)
{
    return clock_ns;
}

void host_end(const char *why)
{
    ended = why;
    processor = NULL;
    fiber_exit();
}

static void *take_memory(size_t size, size_t boundary)
{
    return aligned_alloc(boundary, (size + boundary - 1U) / boundary * boundary);
}

static void *take_chunk(uint32_t size)
{
    return take_memory(size, NET_HEAP_BOUNDARY);
}

static void *take_stack(void)
{
    return take_memory(FIBER_STACK_SIZE, FIBER_STACK_SIZE);
}

static void broken(const void *memory)
{
    (void) memory;

    host_expect("the heap whole", false);
}

static void overrun(const char *name)
{
    (void) name;

    host_expect("no stack overrun", false);
}

static void begin(void)
{
    static const NetHeapHost heap_host = {take_chunk, free, broken};
    static const FiberHost fiber_host = {host_time, take_stack, free, overrun};

    clock_ns = 1000;
    story[0] = '\0';
    ended = NULL;
    processor = NULL;
    processor_wanted = (FiberQueue) {NULL, NULL};
    net_heap_init(&heap_host, HEAP_LIMIT);
    fibers_init(&fiber_host);
}

static void tell(const char *what)
{
    strncat(story, what, sizeof(story) - strlen(story) - 1U);
}

/* All go on until a time, which then comes, and until none can. */
static void run_until(uint64_t time)
{
    fibers_run();
    clock_ns = time;
    fibers_run();
}

/* A thread of the kernel's waits for something that has nothing to do with these locks. */
static void sleep_until(uint64_t time)
{
    int locks = netbsd_let_go(NULL);

    fiber_wait(NULL, time);
    netbsd_take_back(locks, NULL);
}

static struct rumpuser_mtx *mutex;
static struct rumpuser_cv *condition;
static struct rumpuser_rw *lock;

/* One that sleeps with the mutex held, when its name has a second letter, and one that does not. */
static void holds(void *name)
{
    const char *letters = name;
    char first[2] = {letters[0], '\0'};

    netbsd_take_back(DEPTH, NULL);
    rumpuser_mutex_enter(mutex);
    tell(first);
    if (letters[1] != '\0') {
        sleep_until(2000);
        tell(letters + 1);
    }
    rumpuser_mutex_exit(mutex);
    netbsd_let_go(NULL);
}

static void test_mutex(void)
{
    begin();
    rumpuser_mutex_init(&mutex, RUMPUSER_MTX_KMUTEX);
    fiber_new("a", holds, "aA");
    fiber_new("b", holds, "b");
    fiber_new("c", holds, "c");
    fibers_run();
    host_expect_string("one inside", story, "a");
    run_until(2000);
    host_expect_string("then the others in turn", story, "aAbc");
    host_expect_u32("all done", fibers_count(), 0);
    host_expect("a mutex that does not spin", !rumpuser_mutex_spin_p(mutex));
    rumpuser_mutex_destroy(mutex);
}

static void owns(void *lwp)
{
    struct lwp *owner = NULL;

    fiber_set_word(fiber_current(), lwp);
    netbsd_take_back(DEPTH, NULL);
    host_expect_u32("free", (uint32_t) rumpuser_mutex_tryenter(mutex), 0);
    rumpuser_mutex_owner(mutex, &owner);
    host_expect("owned by the thread's own name", owner == lwp);
    host_expect_u32("not a second time", (uint32_t) rumpuser_mutex_tryenter(mutex), EBUSY);
    rumpuser_mutex_exit(mutex);
    rumpuser_mutex_owner(mutex, &owner);
    host_expect("owned by nobody", owner == NULL);
    rumpuser_mutex_enter(mutex);
    rumpuser_mutex_enter(mutex);
    tell("twice");
}

static void test_owner(void)
{
    begin();
    rumpuser_mutex_init(&mutex, RUMPUSER_MTX_SPIN);
    host_expect("one that spins", rumpuser_mutex_spin_p(mutex));
    fiber_new("owner", owns, &clock_ns);
    fibers_run();
    host_expect_string("no thread takes it twice", story, "");
    host_expect("and says so", ended != NULL);
}

/*
 * The kernel's big lock, held by a thread that waits for the processor while
 * the one that has the processor wants the lock (klock.c): neither may keep
 * the other for ever. Neither has a name of the kernel's.
 */
static void has_lock(void *unused)
{
    (void) unused;

    rumpuser_mutex_enter_nowrap(mutex);
    netbsd_take_back(DEPTH, NULL);
    tell("h");
    rumpuser_mutex_exit(mutex);
    netbsd_let_go(NULL);
}

static void has_processor(void *unused)
{
    (void) unused;

    netbsd_take_back(DEPTH, NULL);
    /* The other goes as far as it can. */
    fiber_yield();
    host_expect_u32("held", (uint32_t) rumpuser_mutex_tryenter(mutex), EBUSY);
    netbsd_let_go(NULL);
    rumpuser_mutex_enter_nowrap(mutex);
    netbsd_take_back(DEPTH, NULL);
    tell("p");
    rumpuser_mutex_exit(mutex);
    netbsd_let_go(NULL);
}

static void test_big_lock(void)
{
    begin();
    rumpuser_mutex_init(&mutex, RUMPUSER_MTX_SPIN);
    fiber_new("p", has_processor, NULL);
    fiber_new("h", has_lock, NULL);
    fibers_run();
    host_expect_string("one after the other", story, "hp");
    host_expect("nothing ended", ended == NULL);
    host_expect_u32("all done", fibers_count(), 0);
}

static void waits(void *name)
{
    netbsd_take_back(DEPTH, NULL);
    rumpuser_mutex_enter(mutex);
    rumpuser_cv_wait(condition, mutex);
    tell(name);
    host_expect_u32("with the mutex", (uint32_t) rumpuser_mutex_tryenter(mutex), EBUSY);
    rumpuser_mutex_exit(mutex);
    netbsd_let_go(NULL);
}

static void signals(void *unused)
{
    int waiters;

    (void) unused;

    netbsd_take_back(DEPTH, NULL);
    rumpuser_mutex_enter(mutex);
    rumpuser_cv_signal(condition);
    /* The one woken wants the mutex, which this one still has. */
    sleep_until(2000);
    tell("s");
    rumpuser_mutex_exit(mutex);
    sleep_until(3000);
    rumpuser_cv_has_waiters(condition, &waiters);
    host_expect("one still waits", waiters != 0);
    rumpuser_cv_broadcast(condition);
    host_expect("and counts until it is back",
                (rumpuser_cv_has_waiters(condition, &waiters), waiters != 0));
    netbsd_let_go(NULL);
}

static void hold_condition(int flags)
{
    int waiters;

    begin();
    rumpuser_mutex_init(&mutex, flags);
    rumpuser_cv_init(&condition);
    fiber_new("a", waits, "a");
    fiber_new("b", waits, "b");
    fiber_new("s", signals, NULL);
    fibers_run();
    host_expect_string("nobody back while the mutex is held", story, "");
    run_until(2000);
    host_expect_string("the first back", story, "sa");
    run_until(3000);
    host_expect_string("then the other", story, "sab");
    host_expect("nothing ended", ended == NULL);
    rumpuser_cv_has_waiters(condition, &waiters);
    host_expect("nobody waits", waiters == 0);
    host_expect_u32("all done", fibers_count(), 0);
    rumpuser_cv_destroy(condition);
}

/* With each kind of mutex, but the kernel's that spins, which nobody holds across a wait. */
static void test_condition(void)
{
    hold_condition(RUMPUSER_MTX_KMUTEX);
    hold_condition(RUMPUSER_MTX_SPIN);
}

static void waits_a_while(void *until_signal)
{
    int expected = until_signal != NULL ? 0 : ETIMEDOUT;

    netbsd_take_back(DEPTH, NULL);
    rumpuser_mutex_enter(mutex);
    host_expect_u32("how it ended", (uint32_t) rumpuser_cv_timedwait(condition, mutex, 1, 500),
                    expected);
    tell(until_signal != NULL ? "signalled" : "late");
    rumpuser_mutex_exit(mutex);
    netbsd_let_go(NULL);
}

static void test_timed_wait(void)
{
    begin();
    rumpuser_mutex_init(&mutex, RUMPUSER_MTX_KMUTEX | RUMPUSER_MTX_SPIN);
    rumpuser_cv_init(&condition);
    fiber_new("late", waits_a_while, NULL);
    host_expect("a second and 500 ns", fibers_run() == 1000001500ULL);
    run_until(1000001499ULL);
    host_expect_string("not before", story, "");
    run_until(1000001500ULL);
    host_expect_string("then", story, "late");

    begin();
    rumpuser_mutex_init(&mutex, RUMPUSER_MTX_KMUTEX | RUMPUSER_MTX_SPIN);
    rumpuser_cv_init(&condition);
    fiber_new("signalled", waits_a_while, "s");
    fibers_run();
    rumpuser_cv_signal(condition);
    host_expect("no time to wait for", fibers_run() == FIBER_FOREVER);
    host_expect_string("signalled in time", story, "signalled");
}

static void waits_without(void *unused)
{
    (void) unused;

    rumpuser_mutex_enter_nowrap(mutex);
    rumpuser_cv_wait_nowrap(condition, mutex);
    tell("n");
    rumpuser_mutex_exit(mutex);
}

/* Those with no processor, which these leave alone. */
static void test_nowrap(void)
{
    begin();
    rumpuser_mutex_init(&mutex, RUMPUSER_MTX_SPIN);
    rumpuser_cv_init(&condition);
    fiber_new("n", waits_without, NULL);
    fiber_new("n", waits_without, NULL);
    fibers_run();
    rumpuser_cv_broadcast(condition);
    fibers_run();
    host_expect_string("both back", story, "nn");
}

static void reads(void *name)
{
    const char *letters = name;
    char first[2] = {letters[0], '\0'};
    int held;

    netbsd_take_back(DEPTH, NULL);
    rumpuser_rw_held(RUMPUSER_RW_WRITER, lock, &held);
    host_expect("a writer is another", held == 0);
    rumpuser_rw_enter(RUMPUSER_RW_READER, lock);
    tell(first);
    rumpuser_rw_held(RUMPUSER_RW_READER, lock, &held);
    host_expect("held by a reader", held != 0);
    if (letters[1] != '\0') {
        sleep_until(2000);
    }
    rumpuser_rw_exit(lock);
    netbsd_let_go(NULL);
}

static void writes(void *name)
{
    int held;

    netbsd_take_back(DEPTH, NULL);
    rumpuser_rw_enter(RUMPUSER_RW_WRITER, lock);
    rumpuser_rw_held(RUMPUSER_RW_WRITER, lock, &held);
    host_expect("held by this writer", held != 0);
    host_expect_u32("by nobody else", (uint32_t) rumpuser_rw_tryenter(RUMPUSER_RW_READER, lock),
                    EBUSY);
    tell(name);
    sleep_until(3000);
    tell(name);
    rumpuser_rw_exit(lock);
    netbsd_let_go(NULL);
}

static void test_readers_and_writers(void)
{
    begin();
    rumpuser_rw_init(&lock);
    fiber_new("a", reads, "a+");
    fiber_new("b", reads, "b+");
    fiber_new("w", writes, "w");
    fiber_new("c", reads, "c");
    fiber_new("v", writes, "v");
    fibers_run();
    host_expect_string("readers together, and none past a writer that waits", story, "ab");
    run_until(2000);
    host_expect_string("a writer alone", story, "abw");
    run_until(3000);
    host_expect_string("the writers before the reader", story, "abwwvvc");
    host_expect_u32("all done", fibers_count(), 0);
    rumpuser_rw_destroy(lock);
}

static void changes_kind(void *unused)
{
    (void) unused;

    netbsd_take_back(DEPTH, NULL);
    rumpuser_rw_enter(RUMPUSER_RW_READER, lock);
    rumpuser_rw_enter(RUMPUSER_RW_READER, lock);
    host_expect_u32("not beside another reader", (uint32_t) rumpuser_rw_tryupgrade(lock), EBUSY);
    rumpuser_rw_exit(lock);
    host_expect_u32("alone", (uint32_t) rumpuser_rw_tryupgrade(lock), 0);
    sleep_until(2000);
    host_expect_string("nobody reads beside a writer", story, "");
    rumpuser_rw_downgrade(lock);
    sleep_until(3000);
    host_expect_string("a reader beside a reader", story, "a");
    host_expect_u32("no writer", (uint32_t) rumpuser_rw_tryenter(RUMPUSER_RW_WRITER, lock), EBUSY);
    rumpuser_rw_exit(lock);
    netbsd_let_go(NULL);
}

static void test_change_of_kind(void)
{
    begin();
    rumpuser_rw_init(&lock);
    fiber_new("changes", changes_kind, NULL);
    fiber_new("a", reads, "a");
    run_until(2000);
    run_until(3000);
    host_expect_u32("all done", fibers_count(), 0);
}

void test_tcpip_locks(void)
{
    test_mutex();
    test_owner();
    test_big_lock();
    test_condition();
    test_timed_wait();
    test_nowrap();
    test_readers_and_writers();
    test_change_of_kind();
}

#else

void test_tcpip_locks(void)
{
}

#endif
