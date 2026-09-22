/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "panic.h"

#include "serial.h"
#include "shutdown.h"

void panic(const char *message)
{
    serial_write("PANIC: ");
    serial_write_line(message);

    shutdown_fail();
}
