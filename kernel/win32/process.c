/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "process.h"

#include <stddef.h>

#include "panic.h"
#include "serial.h"

/*
 * There is exactly one process, and the Win32 entry points that update it are
 * reached through the IAT with no argument of their own to carry a context
 * (AVMCCS-A005).
 */
typedef struct
{
    process_exit_handler_t exit_handler;
    uint32_t exit_code;
    bool exited;
} ProcessState;

static ProcessState process_state;

void process_set_exit_handler(process_exit_handler_t handler)
{
    process_state.exit_handler = handler;
}

bool process_has_exited(void)
{
    return process_state.exited;
}

uint32_t process_exit_code(void)
{
    return process_state.exit_code;
}

__attribute__((noreturn)) void process_unimplemented(const char *name)
{
    serial_write("K32_UNIMPLEMENTED: ");
    serial_write_line(name);

    /*
     * The process is over either way, but there is deliberately no exit code:
     * the caller never got an answer, so inventing one would let the run look
     * like an ordinary termination.
     */
    process_state.exited = true;

    if (process_state.exit_handler == NULL) {
        panic("Win32 process terminated with nothing observing it");
    }

    process_state.exit_handler();
}
