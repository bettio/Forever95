/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "shutdown.h"

#include "cpu.h"
#include "ioport.h"

#define ISA_DEBUG_EXIT_PORT 0xF4

/*
 * A single flag rather than a context passed around: the panic and exception
 * paths stop the machine, and they have no argument of their own to carry it.
 */
static bool debug_exit = false;

void shutdown_use_debug_exit(bool enabled)
{
    debug_exit = enabled;
}

void shutdown_exit(uint32_t value)
{
    if (debug_exit) {
        ioport_outl(ISA_DEBUG_EXIT_PORT, value);
    }

    cpu_halt_forever();
}

void shutdown_fail(void)
{
    shutdown_exit(SHUTDOWN_EXIT_FAILURE);
}
