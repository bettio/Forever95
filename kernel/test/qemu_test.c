/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "qemu_test.h"

#include <stddef.h>

#include "cpu.h"
#include "ioport.h"
#include "serial.h"

#define ISA_DEBUG_EXIT_PORT 0xF4

/*
 * The test controller is deliberately a single module-private instance rather
 * than a context passed around: it must stay reachable from the exception and
 * panic paths, which have no argument of their own to carry it.
 */
typedef struct
{
    const char *name;
    bool failed;
} TestState;

static TestState test_state = {NULL, false};

void qemu_test_begin(const char *name)
{
    test_state.name = name;
    test_state.failed = false;

    serial_write("TEST_BEGIN: ");
    serial_write_line(name);
}

bool qemu_test_check(const char *name, bool passed)
{
    serial_write("CHECK: ");
    serial_write(name);

    if (passed) {
        serial_write_line(" PASS");
    } else {
        serial_write_line(" FAIL");
        test_state.failed = true;
    }

    return passed;
}

void qemu_test_fail(const char *reason)
{
    test_state.failed = true;

    serial_write("FAIL_REASON: ");
    serial_write_line(reason);
}

void qemu_test_finish(void)
{
    if (test_state.failed) {
        serial_write_line("TEST_RESULT: FAIL");
        qemu_test_exit(TEST_EXIT_FAILURE);
    }

    serial_write_line("TEST_RESULT: PASS");
    qemu_test_exit(TEST_EXIT_SUCCESS);
}

void qemu_test_exit(uint32_t value)
{
#ifdef CONFIG_QEMU_TEST
    ioport_outl(ISA_DEBUG_EXIT_PORT, value);
#else
    (void) value;
#endif

    cpu_halt_forever();
}
