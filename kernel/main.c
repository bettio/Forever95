/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include <stdbool.h>
#include <stdint.h>

#include "boot_info.h"
#include "boot_memory.h"
#include "boot_objects.h"
#include "cpu.h"
#include "fpu.h"
#include "gdt.h"
#include "idt.h"
#include "k32_image.h"
#include "libk.h"
#include "multiboot1.h"
#include "paging.h"
#include "panic.h"
#include "phys.h"
#include "physmap.h"
#include "pic.h"
#include "pit.h"
#include "process.h"
#include "qemu_test.h"
#include "scheduler.h"
#include "serial.h"
#include "suites.h"
#include "syscall.h"
#include "tss.h"

/*
 * Which suite this boot reports is carried on the Multiboot command line, so a
 * single kernel image serves every test image. Without one, name the suite
 * after the only thing the kernel can prove unaided.
 */
#define DEFAULT_TEST_SUITE "boot.serial"

#define TEST_SUITE_NAME_SIZE 64

/* Laid down by the linker at either end of the kernel stack in .bss. */
extern uint8_t kernel_stack_bottom[];
extern uint8_t kernel_stack_top[];

/* Assembled into the kernel, run only from the KERNEL32 image (user_startup.h). */
extern const uint8_t user_startup_code[];
extern const uint8_t user_startup_code_end[];

/* Too large for the kernel stack, and there is exactly one handover. */
static BootInfo boot_info;

/* Likewise too large for the stack, and there is exactly one address space. */
static PhysAllocator phys_allocator;

/* The boot modules, kept for as long as the kernel runs (ADR-048). */
static BootObjectCatalog boot_objects;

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

static void report_boot_information(uint32_t multiboot_magic, uint32_t multiboot_info_addr)
{
    multiboot1_result_t result =
        multiboot1_read_boot_info(multiboot_magic, multiboot_info_addr, &boot_info);

    if (result == Multiboot1TooManyModules) {
        panic("more boot modules than the kernel can hold");
    }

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

/*
 * The kernel runs where it was loaded, reaches RAM through the direct map,
 * and nothing else is mapped: not page 0, and not the reserved kernel space
 * above the direct map (ADR-051).
 */
static bool is_kernel_space_sound(PhysRange kernel_image)
{
    const VmSpace *space = paging_kernel_space();
    uint32_t pa;
    uint32_t flags;

    bool kernel = vm_lookup(space, kernel_image.base, &pa, &flags) && pa == kernel_image.base &&
                  (flags & VmPageUser) == 0;
    bool physmap = vm_lookup(space, PHYSMAP_BASE + kernel_image.base, &pa, &flags) &&
                   pa == kernel_image.base && (flags & VmPageUser) == 0;

    /* The table every process directory will share, and nothing in it yet. */
    uint32_t stacks = vm_directory_flags(space, VM_KERNEL_STACKS_BASE);
    bool kernel_stacks = (stacks & VmPagePresent) != 0 && (stacks & VmPageUser) == 0 &&
                         !vm_lookup(space, VM_KERNEL_STACKS_BASE, NULL, NULL);

    /* KERNEL32's thunks: open to programs, and read-only for them. */
    bool thunks =
        vm_lookup(space, K32_IMAGE_BASE, NULL, &flags) && flags == (VmPagePresent | VmPageUser);

    return kernel && physmap && kernel_stacks && thunks && !vm_lookup(space, 0, NULL, NULL) &&
           !vm_lookup(space, PHYSMAP_LIMIT, NULL, NULL);
}

typedef struct __attribute__((packed))
{
    uint16_t limit;
    uint32_t base;
} DescriptorTableRegister;

/*
 * The access byte of one descriptor in the table the CPU is using, less the
 * accessed bit, which the CPU sets on its own when it loads the segment.
 */
static uint8_t live_descriptor_access(uint32_t selector)
{
    DescriptorTableRegister gdtr;
    __asm__ __volatile__("sgdt %0" : "=m"(gdtr));

    uint32_t offset = selector & ~7U;

    if (offset + 8 > (uint32_t) gdtr.limit + 1) {
        return 0;
    }

    return ((const uint8_t *) (uintptr_t) gdtr.base)[offset + 5] & 0xFEU;
}

/*
 * PRABI-1 section 4, read back from the table the CPU is using: present
 * flat code and data at ring 0 and at ring 3, the thread-data segment at
 * ring 3, and the task-state segment busy, which only loading it makes it.
 */
static bool is_descriptor_table_prabi(void)
{
    uint16_t task_register;
    __asm__ __volatile__("str %0" : "=r"(task_register));

    return live_descriptor_access(GDT_SELECTOR_KERNEL_CODE) == 0x9A &&
           live_descriptor_access(GDT_SELECTOR_KERNEL_DATA) == 0x92 &&
           live_descriptor_access(GDT_SELECTOR_USER_CODE) == 0xFA &&
           live_descriptor_access(GDT_SELECTOR_USER_DATA) == 0xF2 &&
           live_descriptor_access(GDT_SELECTOR_THREAD_DATA) == 0xF2 &&
           live_descriptor_access(GDT_SELECTOR_TASK_STATE) == 0x8A &&
           task_register == GDT_SELECTOR_TASK_STATE;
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
    tss_init();
    idt_init();
    idt_set_syscall_handler(syscall_dispatch);
    idt_set_user_fault_handler(process_fault);
    idt_set_timer_handler(scheduler_tick);
    idt_set_user_return_handler(scheduler_preempt);
    pic_init();
    fpu_init();
    pit_init();
    pic_unmask(PIT_IRQ_LINE);

    qemu_test_check("gdt", gdt_is_installed());
    qemu_test_check("gdt_prabi", is_descriptor_table_prabi());
    qemu_test_check("idt", idt_is_installed());
    qemu_test_check("pic", pic_open_lines() == (1U << PIT_IRQ_LINE));
    qemu_test_check("x87_present", fpu_is_present());
    qemu_test_check("stack", is_stack_in_bounds());

    report_boot_information(multiboot_magic, multiboot_info_addr);

    qemu_test_check("physical_memory", boot_memory_init(&phys_allocator, &boot_info) == PhysOk);

    uint32_t ignored_kib = boot_memory_ignored_kib(&boot_info);
    if (ignored_kib != 0) {
        serial_write("RAM_IGNORED: kib=");
        serial_write_dec(ignored_kib);
        serial_putc('\n');
    }
    qemu_test_check("boot_objects",
                    boot_objects_build(&boot_objects, &boot_info, &phys_allocator,
                                       boot_memory_kernel_range()) == BootObjectsOk);

    PhysRange kernel_image = boot_memory_kernel_range();
    bool kernel_space =
        paging_build_kernel_space(&phys_allocator, kernel_image) &&
        k32_image_install(paging_kernel_space(), user_startup_code,
                          (uint32_t) (user_startup_code_end - user_startup_code)) == K32ImageOk &&
        is_kernel_space_sound(kernel_image);
    qemu_test_check("kernel_space", kernel_space);

    /* Enabling paging on a directory that failed its checks would only crash. */
    if (!kernel_space) {
        panic("the kernel address space could not be built");
    }

    paging_enable();

    serial_write("PAGING: enabled cr3=");
    serial_write_hex8(cpu_read_cr3());
    serial_putc('\n');
    qemu_test_check("paging", (cpu_read_cr0() & CPU_CR0_PAGING) != 0 &&
                                  cpu_read_cr3() == paging_kernel_space()->directory);

    SuiteContext context = {&boot_info, &phys_allocator, &boot_objects};
    suites_run(suite, &context);

    qemu_test_finish();
}
