/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include <stdbool.h>
#include <stdint.h>

#include "init.h"
#include "libk.h"
#include "qemu_test.h"
#include "serial.h"
#include "suites.h"

/*
 * Which suite this boot reports is carried on the Multiboot command line, so a
 * single kernel image serves every test image. Without one, name the suite
 * after the only thing the kernel can prove unaided.
 */
#define DEFAULT_TEST_SUITE "boot.serial"

#define TEST_SUITE_NAME_SIZE 64

/* Too large for the kernel stack, and there is exactly one bring-up. */
static KernelBoot boot;

static void report_check(const char *name, bool passed)
{
    qemu_test_check(name, passed);
}

void kmain(uint32_t multiboot_magic, uint32_t multiboot_info_addr);

void kmain(uint32_t multiboot_magic, uint32_t multiboot_info_addr)
{
    serial_init();

    char suite[TEST_SUITE_NAME_SIZE];
    kernel_command_last_word(multiboot_magic, multiboot_info_addr, suite, sizeof(suite));

    if (suite[0] == '\0') {
        memcpy(suite, DEFAULT_TEST_SUITE, sizeof(DEFAULT_TEST_SUITE));
    }

    qemu_test_begin(suite);
    kernel_init(multiboot_magic, multiboot_info_addr, report_check, &boot);

    SuiteContext context = {&boot.boot_info, &boot.allocator, &boot.catalog};
    suites_run(suite, &context);

    qemu_test_finish();
}
