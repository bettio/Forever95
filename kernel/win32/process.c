/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "process.h"

#include "kernel32.h"
#include "panic.h"
#include "serial.h"

/*
 * There is exactly one process, and the Win32 entry points that update it are
 * reached through the IAT with no argument of their own to carry a context
 * (AVMCCS-A005).
 */
typedef struct
{
    uint32_t exit_code;
    bool running;
    bool failed;
} ProcessState;

static ProcessState process_state;

void process_enter(uint32_t entry, uint32_t stack_top, void (*return_stub)(void));

__attribute__((noreturn)) void process_leave(void);

/*
 * kernel-abi.md section 10: an entry point that returns rather than calling
 * ExitProcess is treated as ExitProcess(0). This is the address the entry
 * point returns to, so it is reached by a plain ret with the application
 * stack still in place.
 */
static void entry_returned(void)
{
    process_exit(0);
}

process_outcome_t process_run_image(uint32_t entry, uint32_t stack_top)
{
    process_state.exit_code = 0;
    process_state.failed = false;
    process_state.running = true;

    process_enter(entry, stack_top, entry_returned);

    process_state.running = false;

    return process_state.failed ? ProcessFailed : ProcessExited;
}

uint32_t process_exit_code(void)
{
    return process_state.exit_code;
}

__attribute__((noreturn)) void process_exit(uint32_t code)
{
    if (!process_state.running) {
        panic("ExitProcess called with no process running");
    }

    process_state.exit_code = code;

    /*
     * The process controller decides what termination means; the test layer
     * observes it afterwards. Reaching QEMU's debug exit port from here would
     * make the Win32 layer part of the test harness.
     */
    process_leave();
}

__attribute__((noreturn)) void process_unimplemented(const char *name)
{
    serial_write("K32_UNIMPLEMENTED: ");
    serial_write_line(name);

    if (!process_state.running) {
        panic("an unimplemented Win32 entry point was reached outside a process");
    }

    /*
     * Deliberately no exit code: the caller never got an answer, so giving the
     * run one would let it look like an ordinary termination.
     */
    process_state.failed = true;

    process_leave();
}
