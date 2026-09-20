/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include <stdbool.h>
#include <stdint.h>

#include "boot_info.h"
#include "cpu.h"
#include "gdt.h"
#include "idt.h"
#include "libk.h"
#include "multiboot1.h"
#include "qemu_test.h"
#include "serial.h"

/*
 * Which suite this boot reports is carried on the Multiboot command line, so a
 * single kernel image serves every test image. Without one, name the suite
 * after the only thing the kernel can prove unaided.
 */
#define DEFAULT_TEST_SUITE "boot.serial"

#define EXCEPTION_SUITE "boot.exception"

#define FAULT_SUITE "boot.fault"

#define TEST_SUITE_NAME_SIZE 64

/* Laid down by the linker at either end of the kernel stack in .bss. */
extern uint8_t kernel_stack_bottom[];
extern uint8_t kernel_stack_top[];

/* Too large for the kernel stack, and there is exactly one handover. */
static BootInfo boot_info;

/*
 * The two boot paths disagree about the command line: GRUB passes only what
 * was written after the image name, while QEMU's direct Multiboot loader
 * follows the specification and puts the image name first. A suite name never
 * contains a space, so taking the last token reads both correctly.
 */
static void keep_last_token(char text[])
{
    size_t start = 0;

    for (size_t i = 0; text[i] != '\0'; i++) {
        if (text[i] == ' ' || text[i] == '\t') {
            start = i + 1;
        }
    }

    if (start == 0) {
        return;
    }

    size_t i = 0;
    while (text[start + i] != '\0') {
        text[i] = text[start + i];
        i++;
    }
    text[i] = '\0';
}

static void resolve_test_suite(uint32_t multiboot_magic, uint32_t multiboot_info_addr,
                               char out[TEST_SUITE_NAME_SIZE])
{
    bool usable = multiboot1_is_valid_magic(multiboot_magic) &&
                  multiboot1_copy_command_line(multiboot_info_addr, out, TEST_SUITE_NAME_SIZE);

    if (usable) {
        keep_last_token(out);
    }

    if (!usable || out[0] == '\0') {
        memcpy(out, DEFAULT_TEST_SUITE, sizeof(DEFAULT_TEST_SUITE));
    }
}

static bool is_stack_in_bounds(void)
{
    uint32_t esp = cpu_stack_pointer();
    uint32_t low = (uint32_t) (uintptr_t) kernel_stack_bottom;
    uint32_t high = (uint32_t) (uintptr_t) kernel_stack_top;

    return esp > low && esp <= high;
}

/*
 * Raising an exception on purpose is the only way to show that the IDT
 * actually dispatches, and a breakpoint is the one trap whose handler can
 * return, so the rest of the boot proceeds normally afterwards.
 */
static void run_idt_dispatch_check(void)
{
    idt_expect_exception(IDT_VECTOR_BREAKPOINT);
    __asm__ __volatile__("int3");
}

/*
 * The fault path has to be exercised by something the kernel is not expecting,
 * so this raises an invalid opcode and never returns.
 */
static void run_fault_report_check(void)
{
    __asm__ __volatile__("ud2");
}

static void run_suite_behaviour(const char *suite)
{
    if (strcmp(suite, EXCEPTION_SUITE) == 0) {
        run_idt_dispatch_check();
    } else if (strcmp(suite, FAULT_SUITE) == 0) {
        run_fault_report_check();
    }
}

static void report_boot_information(uint32_t multiboot_magic, uint32_t multiboot_info_addr)
{
    multiboot1_result_t result =
        multiboot1_read_boot_info(multiboot_magic, multiboot_info_addr, &boot_info);

    qemu_test_check("memory_map", result == Multiboot1Ok);

    serial_write("MODULE_COUNT: ");
    serial_write_dec((uint32_t) boot_info.modules_len);
    serial_putc('\n');

    const BootModule *application = boot_info_find_application(&boot_info);

    if (application != NULL) {
        serial_write("MODULE_NAME: ");
        serial_write_line(application->name);
    }

    qemu_test_check("app_module_found", application != NULL);
    qemu_test_check("app_module_nonempty",
                    application != NULL && boot_module_size(application) > 0);
}

void kmain(uint32_t multiboot_magic, uint32_t multiboot_info_addr);

void kmain(uint32_t multiboot_magic, uint32_t multiboot_info_addr)
{
    serial_init();

    char suite[TEST_SUITE_NAME_SIZE];
    resolve_test_suite(multiboot_magic, multiboot_info_addr, suite);

    qemu_test_begin(suite);
    serial_write_line("BOOT: entered");

    gdt_init();
    idt_init();

    qemu_test_check("gdt", gdt_is_installed());
    qemu_test_check("idt", idt_is_installed());
    qemu_test_check("stack", is_stack_in_bounds());

    report_boot_information(multiboot_magic, multiboot_info_addr);

    run_suite_behaviour(suite);

    qemu_test_finish();
}
