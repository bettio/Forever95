/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include <stdbool.h>
#include <stdint.h>

#include "boot_info.h"
#include "boot_memory.h"
#include "cpu.h"
#include "format.h"
#include "gdt.h"
#include "idt.h"
#include "libk.h"
#include "multiboot1.h"
#include "phys.h"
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

#define PHYS_SUITE "mm.phys"

#define PE_PARSE_SUITE "pe.parse"

#define TEST_SUITE_NAME_SIZE 64

/* Laid down by the linker at either end of the kernel stack in .bss. */
extern uint8_t kernel_stack_bottom[];
extern uint8_t kernel_stack_top[];

/* Too large for the kernel stack, and there is exactly one handover. */
static BootInfo boot_info;

/* Likewise too large for the stack, and there is exactly one address space. */
static PhysAllocator phys_allocator;

/* Over a kilobyte of section table and data directories. */
static PeHeaders pe_headers;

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

static void write_debug_range(const char *name, PhysRange range)
{
    serial_write("DEBUG: ");
    serial_write(name);
    serial_putc('=');
    serial_write_hex8(range.base);
    serial_putc('-');
    serial_write_hex8((uint32_t) (range.base + range.size));
    serial_putc('\n');
}

static PhysRange allocator_metadata_range(void)
{
    PhysRange range;
    range.base = (uint32_t) (uintptr_t) &phys_allocator;
    range.size = (uint32_t) sizeof(phys_allocator);

    return range;
}

static bool ranges_overlap(PhysRange a, PhysRange b)
{
    return a.base < b.base + b.size && b.base < a.base + a.size;
}

static bool is_range_inside(PhysRange inner, PhysRange outer)
{
    return inner.base >= outer.base &&
           (uint64_t) inner.base + inner.size <= (uint64_t) outer.base + outer.size;
}

/*
 * The kernel image covers the stack and the allocator's own state, so proving
 * it is reserved proves all three. Both ends are checked as well as the whole,
 * because a reservation that was clipped would still contain its own middle.
 */
static bool is_kernel_reserved(PhysRange kernel)
{
    PhysRange first = {kernel.base, 1};
    PhysRange last = {kernel.base + kernel.size - 1, 1};

    return phys_is_range_usable(&phys_allocator, kernel) &&
           !phys_is_range_available(&phys_allocator, kernel) &&
           !phys_is_range_available(&phys_allocator, first) &&
           !phys_is_range_available(&phys_allocator, last) &&
           !phys_is_range_available(&phys_allocator, boot_memory_stack_range());
}

/*
 * Being unavailable is not enough on its own, since memory the allocator does
 * not manage is also unavailable. Releasing the module and taking it back
 * exclusively is what shows it was genuinely held.
 */
static bool is_module_reserved(const BootModule *module)
{
    PhysRange range;
    range.base = module->start;
    range.size = boot_module_size(module);

    if (phys_is_range_available(&phys_allocator, range)) {
        return false;
    }

    if (!phys_is_range_usable(&phys_allocator, range)) {
        return true;
    }

    if (phys_release_range(&phys_allocator, range) != PhysOk) {
        return false;
    }

    if (!phys_is_range_available(&phys_allocator, range)) {
        return false;
    }

    return phys_reserve_range(&phys_allocator, range, PhysReserveExclusive) == PhysOk &&
           !phys_is_range_available(&phys_allocator, range);
}

/*
 * The allocator's state lives in .bss and so is already covered by the kernel
 * reservation. What has to be shown is that it cannot be handed out, and that
 * an allocation lands on memory nothing else owns and gives it all back.
 */
static bool is_allocator_region_sound(const BootInfo *info, PhysRange kernel)
{
    PhysRange metadata = allocator_metadata_range();

    if (!is_range_inside(metadata, kernel)) {
        return false;
    }

    if (phys_is_range_available(&phys_allocator, metadata)) {
        return false;
    }

    size_t count_before = phys_available_count(&phys_allocator);
    uint64_t bytes_before = phys_available_bytes(&phys_allocator);

    PhysRange probe;
    if (phys_allocate_aligned_range(&phys_allocator, 0x1000, 0x1000, &probe) != PhysOk) {
        return false;
    }

    write_debug_range("phys_probe", probe);

    bool sound = (probe.base & 0xFFF) == 0 && phys_is_range_usable(&phys_allocator, probe) &&
                 !phys_is_range_available(&phys_allocator, probe) &&
                 !ranges_overlap(probe, kernel) && !ranges_overlap(probe, metadata);

    for (size_t i = 0; i < info->bootloader_ranges_len; i++) {
        sound = sound && !ranges_overlap(probe, info->bootloader_ranges[i]);
    }

    for (size_t i = 0; i < info->modules_len; i++) {
        PhysRange module;
        module.base = info->modules[i].start;
        module.size = boot_module_size(&info->modules[i]);

        sound = sound && (module.size == 0 || !ranges_overlap(probe, module));
    }

    sound = sound && phys_release_range(&phys_allocator, probe) == PhysOk;

    /* Releasing must merge the range back, not leave the set fragmented. */
    sound = sound && phys_available_count(&phys_allocator) == count_before &&
            phys_available_bytes(&phys_allocator) == bytes_before;

    return sound;
}

static void run_phys_checks(void)
{
    PhysRange kernel = boot_memory_kernel_range();

    serial_write("DEBUG: phys_usable_ranges=");
    serial_write_dec((uint32_t) phys_available_count(&phys_allocator));
    serial_putc('\n');
    serial_write("DEBUG: phys_available_bytes=");
    serial_write_dec((uint32_t) phys_available_bytes(&phys_allocator));
    serial_putc('\n');
    write_debug_range("phys_kernel", kernel);

    qemu_test_check("kernel_reserved", is_kernel_reserved(kernel));

    const BootModule *application = boot_info_find_application(&boot_info);
    if (application != NULL) {
        PhysRange module;
        module.base = application->start;
        module.size = boot_module_size(application);
        write_debug_range("phys_module", module);
    }

    qemu_test_check("module_reserved", application != NULL && is_module_reserved(application));
    qemu_test_check("allocator_region", is_allocator_region_sound(&boot_info, kernel));
}

static void report_pe_error(pe_error_t error)
{
    serial_write("PE_ERROR: ");
    serial_write_line(pe_error_text(error));
}

/*
 * The module is parsed where the bootloader left it. Nothing is written back
 * and every read is bounds checked, so there is no reason to move it first.
 */
static void run_pe_parse_checks(void)
{
    const BootModule *application = boot_info_find_application(&boot_info);

    if (application == NULL) {
        qemu_test_check("pe_headers", false);
        return;
    }

    const uint8_t *bytes = (const uint8_t *) (uintptr_t) application->start;
    pe_error_t error = pe_validate(bytes, boot_module_size(application), &pe_headers);

    if (error != PeOk) {
        report_pe_error(error);
        qemu_test_check("pe_headers", false);
        return;
    }

    serial_write_line("PE: machine=i386");
    serial_write_line("PE: format=PE32");
    serial_write_line("PE: subsystem=CUI");

    serial_write("DEBUG: pe_sections=");
    serial_write_dec((uint32_t) pe_headers.sections_len);
    serial_putc('\n');
    serial_write("DEBUG: pe_image_base=");
    serial_write_hex8(pe_headers.image_base);
    serial_putc('\n');
    serial_write("DEBUG: pe_entry_rva=");
    serial_write_hex8(pe_headers.address_of_entry_point);
    serial_putc('\n');

    qemu_test_check("pe_headers", true);
}

static void run_suite_behaviour(const char *suite)
{
    if (strcmp(suite, EXCEPTION_SUITE) == 0) {
        run_idt_dispatch_check();
    } else if (strcmp(suite, FAULT_SUITE) == 0) {
        run_fault_report_check();
    } else if (strcmp(suite, PHYS_SUITE) == 0) {
        run_phys_checks();
    } else if (strcmp(suite, PE_PARSE_SUITE) == 0) {
        run_pe_parse_checks();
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

    qemu_test_check("physical_memory", boot_memory_init(&phys_allocator, &boot_info) == PhysOk);

    run_suite_behaviour(suite);

    qemu_test_finish();
}
