/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "component_time.h"

#include <stdbool.h>

#include "cpu.h"
#include "deadlines.h"
#include "scheduler.h"

#define MILLISECONDS_PER_TICK 10U

/* The earliest timeout of any component, so that a tick compares one number (ADR-351). */
static Deadlines timeouts;
static bool come;

void component_timeout_set(Component *component, uint32_t channel, uint32_t milliseconds)
{
    /* The tick under way has begun already, so it does not count. */
    uint32_t ticks = (milliseconds + MILLISECONDS_PER_TICK - 1U) / MILLISECONDS_PER_TICK + 1U;
    uint32_t flags = cpu_interrupts_save();

    component->timeout_channel = channel;
    component->timeout_at = scheduler_ticks() + ticks;
    deadlines_note(&timeouts, component->timeout_at);
    cpu_interrupts_restore(flags);
}

void component_timeout_drop(Component *component)
{
    component->timeout_channel = COMPONENT_NO_CHANNEL;
}

void component_timeouts_tick(uint32_t now)
{
    if (deadlines_due(&timeouts, now)) {
        come = true;
    }
}

void component_timeouts_serve(void)
{
    if (!come) {
        return;
    }
    come = false;
    deadlines_clear(&timeouts);

    uint32_t now = scheduler_ticks();
    Component *component = NULL;

    while ((component = component_next(component)) != NULL) {
        uint32_t channel = component->timeout_channel;

        if (channel == COMPONENT_NO_CHANNEL) {
            continue;
        }
        if ((int32_t) (now - component->timeout_at) < 0) {
            deadlines_note(&timeouts, component->timeout_at);
            continue;
        }
        component->timeout_channel = COMPONENT_NO_CHANNEL;
        component_notify_from_kernel(component, component->generation, channel);
    }
}
