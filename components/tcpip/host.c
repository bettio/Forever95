/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * What the layer under the stack asks for (netbsd/host.h), from a component's
 * own calls; and the component's loop, which hands the stack every turn it
 * gets and has itself told when the stack wants the next.
 */

#include "netbsd/host.h"

#include <stdint.h>

#include "forever95/memory.h"
#include "forever95/random.h"
#include "host_loop.h"
#include "microkit.h"
#include "sddf/timer/client.h"
#include "stack.h"

/*
 * The stack's clock ticks a hundred times a second and catches up by itself
 * when it is late. None of its timers is finer than a fifth of a second, so
 * with nothing else to do this is often enough to look at them.
 */
#define LOOK_AGAIN_NS 50000000U

/* The stack's share of the machine's memory: 512 KB with the 4 MB of the smallest, 8 MB with 64. */
#define MEMORY_SHARE 8U

uint64_t host_time(void)
{
    return sddf_timer_time_now(HOST_TIMER_CHANNEL);
}

void host_random(void *into, uint32_t size)
{
    forever95_random(into, size);
}

void *host_take_memory(uint32_t size)
{
    return forever95_memory_take(size);
}

void host_give_memory(void *memory)
{
    forever95_memory_give(memory);
}

void host_say(const char *line)
{
    microkit_dbg_puts(line);
    microkit_dbg_puts("\n");
}

__attribute__((noreturn)) void host_end(const char *why)
{
    host_say(why);
    __builtin_trap();
}

void host_start(const StackClient *client)
{
    stack_start(client, forever95_memory_of_machine() / MEMORY_SHARE);
    sddf_timer_set_timeout(HOST_TIMER_CHANNEL, 0);
}

void host_loop(void)
{
    uint64_t until = stack_run();

    if (until == UINT64_MAX) {
        return;
    }

    uint64_t now = host_time();
    uint64_t wait = until > now ? until - now : 0;

    sddf_timer_set_timeout(HOST_TIMER_CHANNEL, wait > LOOK_AGAIN_NS ? wait : LOOK_AGAIN_NS);
}
