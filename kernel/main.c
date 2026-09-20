/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include <stdint.h>

#include "libk.h"
#include "multiboot1.h"
#include "qemu_test.h"
#include "serial.h"

/*
 * Which suite this boot reports is carried on the Multiboot command line, so a
 * single kernel image serves every test ISO. Without one, name the suite after
 * the only thing the kernel can prove unaided.
 */
#define DEFAULT_TEST_SUITE "boot.serial"

#define TEST_SUITE_NAME_SIZE 64

static void resolve_test_suite(uint32_t multiboot_magic, uint32_t multiboot_info_addr,
                               char out[TEST_SUITE_NAME_SIZE])
{
    bool usable = multiboot1_is_valid_magic(multiboot_magic) &&
                  multiboot1_copy_command_line(multiboot_info_addr, out, TEST_SUITE_NAME_SIZE);

    if (!usable || out[0] == '\0') {
        memcpy(out, DEFAULT_TEST_SUITE, sizeof(DEFAULT_TEST_SUITE));
    }
}

void kmain(uint32_t multiboot_magic, uint32_t multiboot_info_addr);

void kmain(uint32_t multiboot_magic, uint32_t multiboot_info_addr)
{
    serial_init();

    char suite[TEST_SUITE_NAME_SIZE];
    resolve_test_suite(multiboot_magic, multiboot_info_addr, suite);

    qemu_test_begin(suite);
    serial_write_line("BOOT: entered");

    qemu_test_finish();
}
