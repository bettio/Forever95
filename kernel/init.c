/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "init.h"

#include "boot_memory.h"
#include "cpu.h"
#ifdef CONFIG_GUI
#include "card_memory.h"
#include "display.h"
#include "i8042.h"
#include "input_system.h"
#include "shell_page.h"
#include "user32_internal.h"
#endif
#include "atoms.h"
#include "component.h"
#include "console.h"
#include "cpu_vme.h"
#include "entropy.h"
#include "fpu.h"
#include "fw_cfg.h"
#include "gdt.h"
#include "idt.h"
#include "irq.h"
#include "kernel32.h"
#include "kernel_log.h"
#include "libk.h"
#include "multiboot1.h"
#include "paging.h"
#include "panic.h"
#include "physmap.h"
#include "pic.h"
#include "pit.h"
#include "process.h"
#include "registry.h"
#include "rtc.h"
#include "scheduler.h"
#include "sections.h"
#include "serial.h"
#include "shared_objects.h"
#include "shared_views.h"
#include "syscall.h"
#include "system_dlls.h"
#include "thread.h"
#include "tss.h"
#include "user_access.h"

#ifdef CONFIG_VM86
#include "run.h"
#endif

/* Long enough for a host path on QEMU's direct path plus a few words. */
#define COMMAND_LINE_SIZE 128

static cpu_vme_t vme_at_boot;

/* Laid down by the linker at either end of the kernel stack in .bss. */
extern uint8_t kernel_stack_bottom[];
extern uint8_t kernel_stack_top[];

static bool is_word_break(char c)
{
    return c == ' ' || c == '\t';
}

static bool copy_command_line(uint32_t multiboot_magic, uint32_t multiboot_info_addr,
                              char out[COMMAND_LINE_SIZE])
{
    return multiboot1_is_valid_magic(multiboot_magic) &&
           multiboot1_copy_command_line(multiboot_info_addr, out, COMMAND_LINE_SIZE);
}

void kernel_command_last_word(uint32_t multiboot_magic, uint32_t multiboot_info_addr, char out[],
                              size_t out_size)
{
    char line[COMMAND_LINE_SIZE];

    out[0] = '\0';

    if (!copy_command_line(multiboot_magic, multiboot_info_addr, line)) {
        return;
    }

    size_t start = 0;
    for (size_t i = 0; line[i] != '\0'; i++) {
        if (is_word_break(line[i])) {
            start = i + 1;
        }
    }

    size_t len = strlen(&line[start]);
    if (len >= out_size) {
        return;
    }

    memcpy(out, &line[start], len + 1);
}

cpu_vme_t kernel_vme_at_boot(void)
{
    return vme_at_boot;
}

bool kernel_command_has_word(uint32_t multiboot_magic, uint32_t multiboot_info_addr,
                             const char *word)
{
    char line[COMMAND_LINE_SIZE];

    if (!copy_command_line(multiboot_magic, multiboot_info_addr, line)) {
        return false;
    }

    size_t word_len = strlen(word);
    size_t i = 0;

    while (line[i] != '\0') {
        while (is_word_break(line[i])) {
            i++;
        }

        size_t start = i;
        while (line[i] != '\0' && !is_word_break(line[i])) {
            i++;
        }

        if (i - start == word_len && memcmp(&line[start], word, word_len) == 0) {
            return true;
        }
    }

    return false;
}

static bool is_stack_in_bounds(void)
{
    uint32_t esp = cpu_stack_pointer();
    uint32_t low = (uint32_t) (uintptr_t) kernel_stack_bottom;
    uint32_t high = (uint32_t) (uintptr_t) kernel_stack_top;

    return esp > low && esp <= high;
}

static void read_boot_information(uint32_t multiboot_magic, uint32_t multiboot_info_addr,
                                  kernel_init_report_t report, BootInfo *boot_info)
{
    multiboot1_result_t result =
        multiboot1_read_boot_info(multiboot_magic, multiboot_info_addr, boot_info);

    if (result == Multiboot1TooManyModules) {
        panic("more boot modules than the kernel can hold");
    }
    if (result == Multiboot1ModuleLineTooLong) {
        panic("a boot module's line is longer than the kernel can hold");
    }

    report("memory_map", result == Multiboot1Ok);

    serial_write("MODULE_COUNT: ");
    serial_write_dec((uint32_t) boot_info->modules_len);
    serial_putc('\n');

    const BootModule *application = boot_info_find_application(boot_info);

    if (application != NULL) {
        serial_write("MODULE_NAME: ");
        serial_write_line(application->name);
    }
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

    /* The system DLLs' thunks: open to programs, and read-only for them. */
    bool thunks = true;

    for (uint32_t index = 0; index < system_dll_count(); index++) {
        thunks = thunks && vm_lookup(space, system_dll(index)->base, NULL, &flags) &&
                 flags == (VmPagePresent | VmPageUser);
    }

    bool sound = kernel && physmap && kernel_stacks && thunks && !vm_lookup(space, 0, NULL, NULL) &&
                 !vm_lookup(space, PHYSMAP_LIMIT, NULL, NULL);

    /* The file-mapping window's tables, open to programs, shared, and nothing mapped yet. */
    for (uint32_t va = VM_SHARED_VIEWS_BASE; va - VM_SHARED_VIEWS_BASE < VM_SHARED_VIEWS_SIZE;
         va += VM_TABLE_SPAN) {
        uint32_t window = vm_directory_flags(space, va);
        uint32_t open = paging_shared_views_has_table(va) ? VmPagePresent | VmPageUser : 0;
        sound = sound && (window & (VmPagePresent | VmPageUser)) == open &&
                !vm_lookup(space, va, NULL, NULL);
    }
    sound = sound && (vm_directory_flags(space, VM_SHARED_BASE) & VmPagePresent) == 0;

#ifdef CONFIG_GUI
    /* The device window's tables, shared the same way, and nothing mapped yet. */
    for (uint32_t va = DEVICE_MAP_BASE; va - DEVICE_MAP_BASE < DEVICE_MAP_SIZE; va += 0x400000U) {
        uint32_t window = vm_directory_flags(space, va);
        sound = sound && (window & VmPagePresent) != 0 && (window & VmPageUser) == 0 &&
                !vm_lookup(space, va, NULL, NULL);
    }
#endif

    return sound;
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
static bool live_descriptor_in_table(uint32_t selector)
{
    DescriptorTableRegister gdtr;
    __asm__ __volatile__("sgdt %0" : "=m"(gdtr));

    return (selector & ~7U) + 8 <= (uint32_t) gdtr.limit + 1;
}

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
 * ring 3, and the task-state segment busy, which only loading it makes it;
 * then the LDT's slot, in the table and empty, with no LDT loaded (ADR-267),
 * and the BIOS's data area at ring 3.
 */
static bool is_descriptor_table_prabi(void)
{
    uint16_t task_register;
    uint16_t local_table;
    __asm__ __volatile__("str %0" : "=r"(task_register));
    __asm__ __volatile__("sldt %0" : "=r"(local_table));

    return live_descriptor_access(GDT_SELECTOR_KERNEL_CODE) == 0x9A &&
           live_descriptor_access(GDT_SELECTOR_KERNEL_DATA) == 0x92 &&
           live_descriptor_access(GDT_SELECTOR_USER_CODE) == 0xFA &&
           live_descriptor_access(GDT_SELECTOR_USER_DATA) == 0xF2 &&
           live_descriptor_access(GDT_SELECTOR_THREAD_DATA) == 0xF2 &&
           live_descriptor_access(GDT_SELECTOR_TASK_STATE) == 0x8A &&
           task_register == GDT_SELECTOR_TASK_STATE && live_descriptor_in_table(GDT_SELECTOR_LDT) &&
           live_descriptor_access(GDT_SELECTOR_LDT) == 0 && local_table == GDT_SELECTOR_NULL &&
           live_descriptor_access(GDT_SELECTOR_BIOS_DATA) == 0xF2;
}

/*
 * Until here the log lives in the image's small early ring; without frames it
 * simply stays there, since a shorter log is no reason to stop a boot.
 */
static void move_kernel_log(PhysAllocator *allocator)
{
    PhysRange range;

    if (phys_allocate_aligned_range(allocator, KERNEL_LOG_CAPACITY, PHYS_FRAME_SIZE, &range) !=
        PhysOk) {
        return;
    }
    kernel_log_move(kernel_log_machine(), phys_to_virt(range.base), KERNEL_LOG_CAPACITY);
}

/* The file a stress run is asked for through, its factor in decimal (ADR-354). */
#define STRESS_FILE "opt/forever95/stress"
#define STRESS_TEXT_SIZE 4U

/*
 * A run that asks for it has every quantum cut short, the timer interrupting
 * that many times a tick, so that whatever only a switch at an unlucky moment
 * breaks shows sooner. A test run asks through QEMU, not the command line,
 * which has no room left.
 */
static void set_stress(void)
{
    uint8_t text[STRESS_TEXT_SIZE];
    uint32_t length = fw_cfg_read_file(STRESS_FILE, text, sizeof(text));
    uint32_t factor = 0;

    for (uint32_t i = 0; i < length && text[i] >= '0' && text[i] <= '9'; i++) {
        factor = factor * 10U + (uint32_t) (text[i] - '0');
    }
    if (factor <= 1) {
        return;
    }

    scheduler_set_stress(factor);
    serial_write("STRESS: interrupts a tick=");
    serial_write_dec(scheduler_stress());
    serial_putc('\n');
}

void kernel_init(uint32_t multiboot_magic, uint32_t multiboot_info_addr,
                 kernel_init_report_t report, KernelBoot *boot)
{
    serial_write_line("BOOT: entered");

    /* Cut short, its last word would name another suite, or none (ADR-355). */
    if (multiboot1_is_valid_magic(multiboot_magic) &&
        !multiboot1_command_line_fits(multiboot_info_addr, COMMAND_LINE_SIZE)) {
        panic("the kernel command line is longer than the kernel can hold");
    }

    gdt_init();
    tss_init();
    idt_init();

    /* Before anything runs in virtual-8086 mode (ADR-400). */
    vme_at_boot = cpu_vme_off();
    if (vme_at_boot == CpuVmeTurnedOff) {
        serial_write_line("CPU: VME was on, turned off");
    }

    idt_set_syscall_handler(syscall_dispatch);
    idt_set_user_fault_handler(process_fault);
    user_access_ask(process_give_page);
#ifdef CONFIG_VM86
    idt_set_v86_fault_handler(vm86_fault);
#endif
    idt_set_user_entry_handler(scheduler_lock_enter);
    idt_set_kernel_interrupt_handler(scheduler_kernel_interrupted);
    idt_set_user_return_handler(process_return_to_user);
    pic_init();
    if (fpu_init()) {
        serial_write_line("CPU: SSE registers for programs");
    }
#ifdef CONFIG_GUI
    /* Before the kernel's space is made, whose device window takes what it finds. */
    if (card_memory_init()) {
        serial_write_line("CPU: write combining for a card's memory");
    }
#endif
    pit_init();
    set_stress();
    scheduler_time_init();
    entropy_init();
    irq_register(PIT_IRQ_LINE, scheduler_tick, NULL);
    irq_unmask(PIT_IRQ_LINE);
    rtc_init(scheduler_milliseconds);
    /* The clock chip's line is the second controller's, behind the first one's line 2. */
    uint16_t lines_wanted = (1U << PIT_IRQ_LINE) | (1U << 2) | (1U << RTC_IRQ_LINE);

#ifdef CONFIG_GUI
    /*
     * The lines are open from boot, whether or not anything reads input, so
     * every GUI run shows that a key or a move cannot upset it (ADR-081).
     */
    I8042Devices input = i8042_init(input_system_ring(), scheduler_ticks);
    serial_write("INPUT: ps2 controller=");
    serial_write_dec(input.controller ? 1 : 0);
    serial_write(" keyboard=");
    serial_write_dec(input.keyboard ? 1 : 0);
    serial_write(" mouse=");
    serial_write_dec(input.mouse ? 1 : 0);
    serial_write(" resolution=");
    serial_write_dec(input.mouse_set_up.resolution);
    serial_write(" rate=");
    serial_write_dec(input.mouse_set_up.rate);
    serial_write(" wheel=");
    serial_write_dec(input.mouse_set_up.wheel ? 1 : 0);
    serial_putc('\n');
    input_system_set_wheel(input.mouse_set_up.wheel);

    lines_wanted |= input.lines;
#endif

    report("gdt", gdt_is_installed());
    report("gdt_prabi", is_descriptor_table_prabi());
    report("idt", idt_is_installed());
    report("pic", pic_open_lines() == lines_wanted);
    report("x87_present", fpu_is_present());
    report("stack", is_stack_in_bounds());

    read_boot_information(multiboot_magic, multiboot_info_addr, report, &boot->boot_info);

    report("physical_memory", boot_memory_init(&boot->allocator, &boot->boot_info) == PhysOk);

    uint32_t ignored_kib = boot_memory_ignored_kib(&boot->boot_info);
    if (ignored_kib != 0) {
        serial_write("RAM_IGNORED: kib=");
        serial_write_dec(ignored_kib);
        serial_putc('\n');
    }
    /* Copying every module can take many ticks, and nothing here is a top half's (ADR-079). */
    irq_window_enter();
    boot_objects_error_t objects = boot_objects_build(&boot->catalog, &boot->boot_info,
                                                      &boot->allocator, boot_memory_kernel_range());
    irq_window_leave();
    report("boot_objects", objects == BootObjectsOk);

    PhysRange kernel_image = boot_memory_kernel_range();
    bool kernel_space = paging_build_kernel_space(&boot->allocator, kernel_image) &&
                        system_dlls_install(paging_kernel_space()) &&
                        is_kernel_space_sound(kernel_image);
    report("kernel_space", kernel_space);

    /* Enabling paging on a directory that failed its checks would only crash. */
    if (!kernel_space) {
        panic("the kernel address space could not be built");
    }

    paging_enable();

    serial_write("PAGING: enabled cr3=");
    serial_write_hex8(cpu_read_cr3());
    serial_putc('\n');
    report("paging", (cpu_read_cr0() & CPU_CR0_PAGING) != 0 &&
                         cpu_read_cr3() == paging_kernel_space()->directory);

    /* Taken before any program runs, so no run grows the kernel's memory. */
    move_kernel_log(&boot->allocator);
    _Static_assert(VM_SHARED_VIEWS_SIZE / SHARED_VIEWS_GRANULE <= SHARED_VIEWS_GRANULES,
                   "the window's granules must fit their map");
    /* The window's last granule is the shell's page, which no mapping takes (ADR-217). */
    uint32_t views_size = paging_shared_views_size();

    if (views_size > VM_SHARED_VIEWS_SIZE - SHARED_VIEWS_GRANULE) {
        views_size = VM_SHARED_VIEWS_SIZE - SHARED_VIEWS_GRANULE;
    }
    shared_views_init(shared_views_machine(), VM_SHARED_VIEWS_BASE, views_size);
    if (!shared_objects_boot(&boot->allocator, kernel32_mapping_teardown) ||
        !atoms_boot(&boot->allocator) || !thread_fpu_boot(&boot->allocator) ||
        !thread_running_page_boot(paging_kernel_space()) || !sections_boot(&boot->allocator) ||
        !thread_calls_boot(&boot->allocator) || !consoles_boot(&boot->allocator) ||
        !components_boot(&boot->allocator)) {
        panic("the machine's object table could not be made");
    }
    report("registry", registry_boot(&boot->allocator));

    const BootObject *system_ini = boot_objects_find(&boot->catalog, K32_SYSTEM_INI_MODULE_NAME);

    if (!k32_profiles_boot(&boot->allocator,
                           system_ini != NULL ? boot_object_data(system_ini) : NULL,
                           system_ini != NULL ? system_ini->bytes.size : 0)) {
        panic("the profile files' memory could not be taken");
    }

#ifdef CONFIG_GUI
    display_init(&boot->boot_info, paging_device_map());
    display_init_desktop(&boot->allocator);
    (void) user32_saved_bits_init(&boot->allocator);
    (void) user32_menu_track_init(&boot->allocator);
    if (!user32_desktop_boot(&boot->allocator)) {
        panic("the desktop's memory could not be taken");
    }
    if (!shell_page_boot(&boot->allocator)) {
        panic("the shell's page could not be taken");
    }
    user32_region_init(&boot->allocator);
    user32_hot_keys_init(&boot->allocator);
    user32_attachments_init(&boot->allocator);
    user32_console_view_init();
#endif
}
