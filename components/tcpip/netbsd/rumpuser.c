/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: the functions and types here are named, and take what they
 * take, as rump/rumpuser.h has them.
 */

/*
 * What NetBSD's kernel asks of the program it runs in, its rumpuser(3), over
 * the fibers, the heap and the host beside this (ADR-697); its locks are in
 * rumpuser_locks.c. NetBSD's librumpuser does the same over a Unix's threads.
 *
 * Errors are NetBSD's numbers.
 */

#define RUMP__CURLWP_PRIVATE

#include <sys/errno.h>
#include <sys/param.h>
#include <sys/stdarg.h>
#include <sys/systm.h>

#include <rump/rumpuser.h>

#include "fibers.h"
#include "host.h"
#include "log_bound.h"
#include "net_heap.h"
#include "netbsd_layer.h"

/* The version of the interface this was written for: NetBSD counts it up with every change. */
_Static_assert(RUMPUSER_VERSION == 17, "rump/rumpuser.h is another interface");

#define NS_PER_SECOND 1000000000ULL
#define LINE_SIZE 128U

static struct rumpuser_hyperup kernel;

int netbsd_let_go(void *interlock)
{
    int locks;

    kernel.hyp_backend_unschedule(0, &locks, interlock);

    return locks;
}

void netbsd_take_back(int locks, void *interlock)
{
    kernel.hyp_backend_schedule(locks, interlock);
}

int rumpuser_init(int version, const struct rumpuser_hyperup *hyperup)
{
    if (version != RUMPUSER_VERSION) {
        return EINVAL;
    }
    kernel = *hyperup;

    return 0;
}

/* Memory. */

int rumpuser_malloc(size_t size, int alignment, void **out)
{
    *out = net_heap_take(size, alignment > 0 ? (uint32_t) alignment : 0);

    return *out != NULL ? 0 : ENOMEM;
}

void rumpuser_free(void *memory, size_t size)
{
    (void) size;

    net_heap_give(memory);
}

int rumpuser_anonmmap(void *preferred, size_t size, int alignment_bits, int executable, void **out)
{
    (void) preferred;

    if (executable) {
        return EINVAL;
    }

    if (rumpuser_malloc(size, alignment_bits > PAGE_SHIFT ? 1 << alignment_bits : PAGE_SIZE, out) !=
        0) {
        return ENOMEM;
    }
    memset(*out, 0, size);

    return 0;
}

void rumpuser_unmap(void *memory, size_t size)
{
    rumpuser_free(memory, size);
}

/* Time. Nobody asks a network stack for the date, so its wall clock starts where it does. */

int rumpuser_clock_gettime(int clock, int64_t *seconds, long *nanoseconds)
{
    uint64_t now = host_time();

    (void) clock;
    *seconds = (int64_t) (now / NS_PER_SECOND);
    *nanoseconds = (long) (now % NS_PER_SECOND);

    return 0;
}

int rumpuser_clock_sleep(int clock, int64_t seconds, long nanoseconds)
{
    uint64_t until = (uint64_t) seconds * NS_PER_SECOND + (uint64_t) nanoseconds;
    uint64_t now = host_time();

    if (clock == RUMPUSER_CLOCK_RELWALL) {
        until += now;
    }
    /* The kernel's clock, which has fallen behind, ticks on until it has caught up. */
    if (until <= now) {
        return 0;
    }

    int locks = netbsd_let_go(NULL);

    fiber_wait(NULL, until);
    netbsd_take_back(locks, NULL);

    return 0;
}

/* Settings. */

/*
 * A limit on its memory (RUMP_MEMLIMIT) the kernel is not told of. Past nine
 * tenths of one its page daemon looks for memory to give back over and over,
 * without a wait when no thread is short of any (uvm_pageout), and here no
 * other would go on again. The heap has the limit, and what is past it fails.
 */
int rumpuser_getparam(const char *name, void *value, size_t size)
{
    if (strcmp(name, RUMPUSER_PARAM_NCPU) == 0) {
        strlcpy(value, "1", size);
        return 0;
    }
    if (strcmp(name, RUMPUSER_PARAM_HOSTNAME) == 0) {
        strlcpy(value, "forever95", size);
        return 0;
    }

    return ENOENT;
}

/* No system call is made, so no error goes back to one. */
void rumpuser_seterrno(int error)
{
    (void) error;
}

int rumpuser_getrandom(void *into, size_t size, int flags, size_t *got)
{
    (void) flags;
    host_random(into, size);
    *got = size;

    return 0;
}

/* What the kernel says, a line at a time. */

static char line[LINE_SIZE];
static uint32_t line_length;

/* Whether these are its last words, which come behind the time as every line does. */
static bool is_panic(void)
{
    static const char word[] = "panic: ";

    for (const char *at = line; *at != '\0'; at++) {
        if (strncmp(at, word, sizeof(word) - 1U) == 0) {
            return true;
        }
    }

    return false;
}

static void say_line(void)
{
    static LogBound bound;
    uint32_t left_out = 0;

    if (!is_panic() && !log_bound_allows(&bound, host_time(), &left_out)) {
        return;
    }
    if (left_out != 0) {
        char text[LINE_SIZE];

        snprintf(text, sizeof(text), "%u lines like these are left out", left_out);
        host_say(text);
    }
    host_say(line);
}

void rumpuser_putchar(int character)
{
    if (character != '\n' && line_length < LINE_SIZE - 1U) {
        line[line_length++] = (char) character;
        return;
    }
    line[line_length] = '\0';
    line_length = 0;
    say_line();
}

void rumpuser_dprintf(const char *format, ...)
{
    char text[LINE_SIZE];
    va_list arguments;

    va_start(arguments, format);
    vsnprintf(text, sizeof(text), format, arguments);
    va_end(arguments);
    for (const char *at = text; *at != '\0'; at++) {
        rumpuser_putchar(*at);
    }
}

int rumpuser_kill(int64_t process, int signal)
{
    (void) process;
    (void) signal;

    return 0;
}

__dead void rumpuser_exit(int status)
{
    host_end(status == RUMPUSER_PANIC ? "the network stack stopped itself"
                                      : "the network stack ended");
}

int rumpuser_daemonize_begin(void)
{
    return 0;
}

int rumpuser_daemonize_done(int error)
{
    return error;
}

/* Everything is linked in, and the kernel finds it in its own link sets. */
void rumpuser_dl_bootstrap(rump_modinit_fn modules, rump_symload_fn symbols,
                           rump_compload_fn components, rump_evcntattach_fn counters)
{
    (void) modules;
    (void) symbols;
    (void) components;
    (void) counters;
}

/* Threads. */

/* What a thread starts with; what its entry returns nobody asks for. */
typedef struct
{
    void *(*entry)(void *);
    void *argument;
} ThreadStart;

static void start_thread(void *context)
{
    ThreadStart start = *(ThreadStart *) context;

    net_heap_give(context);
    (void) start.entry(start.argument);
}

int rumpuser_thread_create(void *(*entry)(void *), void *argument, const char *name, int joinable,
                           int priority, int processor, void **out)
{
    ThreadStart *start = net_heap_take(sizeof(*start), 0);

    (void) priority;
    (void) processor;
    if (start == NULL) {
        return ENOMEM;
    }
    *start = (ThreadStart) {entry, argument};

    Fiber *fiber = fiber_new(name, start_thread, start);

    if (fiber == NULL) {
        net_heap_give(start);
        return ENOMEM;
    }
    if (joinable) {
        fiber_keep(fiber);
    }
    *out = fiber;

    return 0;
}

__dead void rumpuser_thread_exit(void)
{
    fiber_exit();
}

int rumpuser_thread_join(void *thread)
{
    int locks = netbsd_let_go(NULL);

    fiber_join(thread);
    netbsd_take_back(locks, NULL);

    return 0;
}

/* The kernel's own name for the thread that runs, its lwp. */

void rumpuser_curlwpop(int operation, struct lwp *lwp)
{
    if (operation == RUMPUSER_LWP_SET) {
        fiber_set_word(fiber_current(), lwp);
    } else if (operation == RUMPUSER_LWP_CLEAR) {
        fiber_set_word(fiber_current(), NULL);
    }
}

struct lwp *rumpuser_curlwp(void)
{
    return fiber_word(fiber_current());
}
