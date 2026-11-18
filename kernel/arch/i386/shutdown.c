/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "shutdown.h"

#include "cpu.h"
#include "ioport.h"

#define ISA_DEBUG_EXIT_PORT 0xF4

/* The 8042's command port, its input-full bit, and the command that pulses the reset line. */
#define I8042_COMMAND_PORT 0x64
#define I8042_INPUT_FULL 0x02U
#define I8042_PULSE_RESET 0xFEU
#define I8042_WAIT_TRIES 0x10000U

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

/*
 * The 8042 takes a command only once its input buffer is empty; one that
 * never empties gets the command anyway. A machine the pulse does not reset
 * halts, as a shut down does.
 */
void shutdown_restart(void)
{
    if (debug_exit) {
        ioport_outl(ISA_DEBUG_EXIT_PORT, SHUTDOWN_EXIT_SUCCESS);
    }

    for (uint32_t tries = 0;
         tries < I8042_WAIT_TRIES && (ioport_inb(I8042_COMMAND_PORT) & I8042_INPUT_FULL) != 0;
         tries++) {
    }
    ioport_outb(I8042_COMMAND_PORT, I8042_PULSE_RESET);

    cpu_halt_forever();
}
