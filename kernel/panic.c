/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "panic.h"

#include "cpu.h"
#include "serial.h"
#include "shutdown.h"

/*
 * Interrupts off first: a tick taken from here could switch to another
 * thread, which would run on in whatever state made the kernel give up.
 */
void panic(const char *message)
{
    cpu_disable_interrupts();

    serial_write("PANIC: ");
    serial_write_line(message);

    shutdown_fail();
}
