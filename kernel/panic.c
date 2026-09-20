/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "panic.h"

#include "cpu.h"
#include "qemu_test.h"
#include "serial.h"

void panic(const char *message)
{
    serial_write("PANIC: ");
    serial_write_line(message);

#ifdef CONFIG_QEMU_TEST
    qemu_test_exit(TEST_EXIT_FAILURE);
#else
    cpu_halt_forever();
#endif
}
