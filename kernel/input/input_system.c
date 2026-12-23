/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "input_system.h"

#include "cpu.h"
#include "panic.h"

/*
 * One per machine, like the devices feeding it; zeroed storage is an empty
 * ring, so it is ready before any driver starts.
 */
static InputRing system_ring;
static bool wheel_present;

InputRing *input_system_ring(void)
{
    if (cpu_interrupts_enabled()) {
        panic("the input ring was reached with interrupts on");
    }

    return &system_ring;
}

bool input_system_push(const InputEvent *event)
{
    uint32_t flags = cpu_interrupts_save();
    bool pushed = input_ring_push(&system_ring, event);

    cpu_interrupts_restore(flags);

    return pushed;
}

bool input_system_pop(InputEvent *out)
{
    uint32_t flags = cpu_interrupts_save();
    bool popped = input_ring_pop(&system_ring, out);

    cpu_interrupts_restore(flags);

    return popped;
}

void input_system_set_wheel(bool present)
{
    wheel_present = present;
}

bool input_system_has_wheel(void)
{
    return wheel_present;
}
