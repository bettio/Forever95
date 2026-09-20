/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "suites.h"

#include <stdbool.h>
#include <stdint.h>

#include "app_load.h"
#include "boot_memory.h"
#include "format.h"
#include "idt.h"
#include "libk.h"
#include "phys.h"
#include "qemu_test.h"
#include "serial.h"

#define EXCEPTION_SUITE "boot.exception"

#define FAULT_SUITE "boot.fault"

#define PHYS_SUITE "mm.phys"

#define PE_PARSE_SUITE "pe.parse"

#define PE_MAP_SUITE "pe.map"

/* Over a kilobyte of section table and data directories. */
static PeHeaders pe_headers;

/* Carries the headers as well, so it is far too large for the stack. */
static LoadedImage loaded_image;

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

static PhysRange allocator_metadata_range(const PhysAllocator *allocator)
{
    PhysRange range;
    range.base = (uint32_t) (uintptr_t) allocator;
    range.size = (uint32_t) sizeof(*allocator);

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
static bool is_kernel_reserved(const PhysAllocator *allocator, PhysRange kernel)
{
    PhysRange first = {kernel.base, 1};
    PhysRange last = {kernel.base + kernel.size - 1, 1};

    return phys_is_range_usable(allocator, kernel) && !phys_is_range_available(allocator, kernel) &&
           !phys_is_range_available(allocator, first) &&
           !phys_is_range_available(allocator, last) &&
           !phys_is_range_available(allocator, boot_memory_stack_range());
}

/*
 * Being unavailable is not enough on its own, since memory the allocator does
 * not manage is also unavailable. Releasing the module and taking it back
 * exclusively is what shows it was genuinely held.
 */
static bool is_module_reserved(PhysAllocator *allocator, const BootModule *module)
{
    PhysRange range;
    range.base = module->start;
    range.size = boot_module_size(module);

    if (phys_is_range_available(allocator, range)) {
        return false;
    }

    if (!phys_is_range_usable(allocator, range)) {
        return true;
    }

    if (phys_release_range(allocator, range) != PhysOk) {
        return false;
    }

    if (!phys_is_range_available(allocator, range)) {
        return false;
    }

    return phys_reserve_range(allocator, range, PhysReserveExclusive) == PhysOk &&
           !phys_is_range_available(allocator, range);
}

/*
 * The allocator's state lives in .bss and so is already covered by the kernel
 * reservation. What has to be shown is that it cannot be handed out, and that
 * an allocation lands on memory nothing else owns and gives it all back.
 */
static bool is_allocator_region_sound(const SuiteContext *context, PhysRange kernel)
{
    const BootInfo *info = context->boot_info;
    PhysAllocator *allocator = context->allocator;
    PhysRange metadata = allocator_metadata_range(allocator);

    if (!is_range_inside(metadata, kernel)) {
        return false;
    }

    if (phys_is_range_available(allocator, metadata)) {
        return false;
    }

    size_t count_before = phys_available_count(allocator);
    uint64_t bytes_before = phys_available_bytes(allocator);

    PhysRange probe;
    if (phys_allocate_aligned_range(allocator, 0x1000, 0x1000, &probe) != PhysOk) {
        return false;
    }

    write_debug_range("phys_probe", probe);

    bool sound = (probe.base & 0xFFF) == 0 && phys_is_range_usable(allocator, probe) &&
                 !phys_is_range_available(allocator, probe) && !ranges_overlap(probe, kernel) &&
                 !ranges_overlap(probe, metadata);

    for (size_t i = 0; i < info->bootloader_ranges_len; i++) {
        sound = sound && !ranges_overlap(probe, info->bootloader_ranges[i]);
    }

    for (size_t i = 0; i < info->modules_len; i++) {
        PhysRange module;
        module.base = info->modules[i].start;
        module.size = boot_module_size(&info->modules[i]);

        sound = sound && (module.size == 0 || !ranges_overlap(probe, module));
    }

    sound = sound && phys_release_range(allocator, probe) == PhysOk;

    /* Releasing must merge the range back, not leave the set fragmented. */
    sound = sound && phys_available_count(allocator) == count_before &&
            phys_available_bytes(allocator) == bytes_before;

    return sound;
}

static void run_phys_checks(const SuiteContext *context)
{
    PhysAllocator *allocator = context->allocator;
    PhysRange kernel = boot_memory_kernel_range();

    serial_write("DEBUG: phys_usable_ranges=");
    serial_write_dec((uint32_t) phys_available_count(allocator));
    serial_putc('\n');
    serial_write("DEBUG: phys_available_bytes=");
    serial_write_dec((uint32_t) phys_available_bytes(allocator));
    serial_putc('\n');
    write_debug_range("phys_kernel", kernel);

    qemu_test_check("kernel_reserved", is_kernel_reserved(allocator, kernel));

    const BootModule *application = boot_info_find_application(context->boot_info);
    if (application != NULL) {
        PhysRange module;
        module.base = application->start;
        module.size = boot_module_size(application);
        write_debug_range("phys_module", module);
    }

    qemu_test_check("module_reserved",
                    application != NULL && is_module_reserved(allocator, application));
    qemu_test_check("allocator_region", is_allocator_region_sound(context, kernel));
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
static void run_pe_parse_checks(const SuiteContext *context)
{
    const BootModule *application = boot_info_find_application(context->boot_info);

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

/*
 * Every mapped section is compared against the staging copy it came from,
 * so the check needs no constant from the fixture and stays true whatever
 * the linker decides to emit.
 */
static bool section_matches_file(const PeSection *section)
{
    uint32_t copy_size = pe_section_copy_size(section);

    if (copy_size == 0) {
        return false;
    }

    const uint8_t *mapped =
        (const uint8_t *) (uintptr_t) (loaded_image.image.base + section->virtual_address);
    const uint8_t *staged =
        (const uint8_t *) (uintptr_t) (loaded_image.staging.base + section->pointer_to_raw_data);

    return memcmp(mapped, staged, copy_size) == 0;
}

static bool section_is_zero(const PeSection *section)
{
    const uint8_t *mapped =
        (const uint8_t *) (uintptr_t) (loaded_image.image.base + section->virtual_address);

    for (uint32_t i = 0; i < section->virtual_size; i++) {
        if (mapped[i] != 0) {
            return false;
        }
    }

    return true;
}

/*
 * Everything between the end of one section and the start of the next must be
 * zero. This deliberately measures from VirtualSize, which comes straight out
 * of the file, rather than from the copy length the loader computed: a check
 * expressed in terms of the value under test would hold however wrong that
 * value was. A literal SizeOfRawData copy lands precisely here, because file
 * alignment rounds the raw size up past the end of the section.
 */
static bool image_gaps_are_zero(void)
{
    const PeHeaders *headers = &loaded_image.headers;

    for (size_t i = 0; i < headers->sections_len; i++) {
        const PeSection *section = &headers->sections[i];
        uint32_t gap_start = section->virtual_address + section->virtual_size;
        uint32_t gap_end = headers->size_of_image;

        for (size_t j = 0; j < headers->sections_len; j++) {
            uint32_t other = headers->sections[j].virtual_address;

            if (other >= gap_start && other < gap_end) {
                gap_end = other;
            }
        }

        const uint8_t *gap = (const uint8_t *) (uintptr_t) (loaded_image.image.base + gap_start);

        for (uint32_t offset = 0; offset < gap_end - gap_start; offset++) {
            if (gap[offset] != 0) {
                return false;
            }
        }
    }

    return true;
}

static bool entry_point_is_in_image(void)
{
    const PeHeaders *headers = &loaded_image.headers;
    uint32_t rva = headers->address_of_entry_point;

    if (rva < headers->size_of_headers || rva >= headers->size_of_image) {
        return false;
    }

    for (size_t i = 0; i < headers->sections_len; i++) {
        const PeSection *section = &headers->sections[i];

        if ((section->characteristics & IMAGE_SCN_MEM_EXECUTE) == 0) {
            continue;
        }

        if (rva >= section->virtual_address &&
            rva < section->virtual_address + section->virtual_size) {
            return true;
        }
    }

    return false;
}

static void run_pe_map_checks(const SuiteContext *context)
{
    const BootModule *application = boot_info_find_application(context->boot_info);

    if (application == NULL) {
        qemu_test_check("image_mapped", false);
        return;
    }

    pe_error_t error = app_load_image(context->allocator, application, &loaded_image);

    if (error != PeOk) {
        report_pe_error(error);
        qemu_test_check("image_mapped", false);
        return;
    }

    write_debug_range("pe_image", loaded_image.image);
    write_debug_range("pe_staging", loaded_image.staging);
    serial_write("DEBUG: pe_entry=");
    serial_write_hex8(loaded_image.entry_point);
    serial_putc('\n');

    qemu_test_check("image_mapped", true);

    const PeSection *text = pe_find_section(&loaded_image.headers, ".text");
    const PeSection *data = pe_find_section(&loaded_image.headers, ".data");
    const PeSection *bss = pe_find_section(&loaded_image.headers, ".bss");

    qemu_test_check("section_text", text != NULL && section_matches_file(text));
    qemu_test_check("section_data", data != NULL && section_matches_file(data));
    qemu_test_check("bss_zero", bss != NULL && bss->size_of_raw_data == 0 && section_is_zero(bss));
    qemu_test_check("raw_clipped", image_gaps_are_zero());
    qemu_test_check("entrypoint_in_image", entry_point_is_in_image());
}

void suites_run(const char *name, const SuiteContext *context)
{
    if (strcmp(name, EXCEPTION_SUITE) == 0) {
        run_idt_dispatch_check();
    } else if (strcmp(name, FAULT_SUITE) == 0) {
        run_fault_report_check();
    } else if (strcmp(name, PHYS_SUITE) == 0) {
        run_phys_checks(context);
    } else if (strcmp(name, PE_PARSE_SUITE) == 0) {
        run_pe_parse_checks(context);
    } else if (strcmp(name, PE_MAP_SUITE) == 0) {
        run_pe_map_checks(context);
    }
}
