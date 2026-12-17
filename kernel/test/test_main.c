/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include <stdbool.h>
#include <stdint.h>

#include "boot_info.h"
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

/* The word a screenshot's command line starts with: the display driver first. */
#define DISPLAY_FIRST_WORD "display"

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

    /* Every test boot but one supplies a program, so its absence is a finding. */
    const BootModule *application = boot_info_find_application(&boot.boot_info);
    qemu_test_check("app_module_found", application != NULL);
    qemu_test_check("app_module_nonempty",
                    application != NULL && boot_module_size(application) > 0);

    SuiteContext context = {&boot.boot_info, &boot.allocator, &boot.catalog};

    /* A screenshot's boot carries the display driver, started before the suite (ADR-403). */
    if (kernel_command_has_word(multiboot_magic, multiboot_info_addr, DISPLAY_FIRST_WORD)) {
        suites_start_display(&context);
    }

    suites_run(suite, &context);

    qemu_test_finish();
}
