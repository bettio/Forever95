/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "idt.h"

#include "cpu.h"
#include "gdt.h"
#include "irq.h"
#include "libk.h"
#include "pic.h"
#include "serial.h"
#include "shutdown.h"
#include "trap_frame.h"
#include "vm.h"

#define IDT_ENTRIES_LEN 256

/* Present, 32-bit interrupt gates: one only the kernel can raise, one a program can. */
#define GATE_INTERRUPT_RING0 0x8E
#define GATE_INTERRUPT_RING3 0xEE

typedef struct
{
    uint16_t offset_low;
    uint16_t selector;
    uint8_t reserved;
    uint8_t type_and_attributes;
    uint16_t offset_high;
} IdtEntry;

_Static_assert(sizeof(IdtEntry) == 8, "IDT gates are 8 bytes");

typedef struct
{
    uint16_t limit;
    uint32_t base;
} __attribute__((packed)) IdtRegister;

_Static_assert(sizeof(IdtRegister) == 6, "IDTR is a 6 byte operand");

/*
 * Register state as exception_common leaves it: the pusha block, then the
 * vector and error code the stub pushed, then what the CPU itself pushed.
 */
#define PAGE_FAULT_VECTOR 14U

/* Page fault error code bits: the page was present, the access was a write. */
#define PAGE_FAULT_PRESENT 0x1U
#define PAGE_FAULT_WRITE 0x2U

static IdtEntry idt_entries[IDT_ENTRIES_LEN];

static bool has_expected_vector = false;
static uint32_t expected_vector = 0;

/* What the last expected exception looked like on entry, for the test to read. */
static TrapFrame expected_frame;
static bool has_expected_frame = false;

static const char *const exception_mnemonics[IDT_CPU_EXCEPTION_VECTORS] = {
    "#DE",  "#DB",  "#NMI", "#BP",  "#OF",  "#BR", "#UD", "#NM", "#DF",  "#CSO", "#TS",
    "#NP",  "#SS",  "#GP",  "#PF",  "#RSV", "#MF", "#AC", "#MC", "#XM",  "#VE",  "#CP",
    "#RSV", "#RSV", "#RSV", "#RSV", "#RSV", "#HV", "#VC", "#SX", "#RSV", "#RSV"};

extern void exception_stub_0(void);

/*
 * The stubs are emitted by a macro in exceptions.S and are laid out
 * consecutively, but their sizes differ, so each one is declared and taken
 * individually rather than indexed from the first.
 */
#define DECLARE_STUB(vector) extern void exception_stub_##vector(void)

DECLARE_STUB(1);
DECLARE_STUB(2);
DECLARE_STUB(3);
DECLARE_STUB(4);
DECLARE_STUB(5);
DECLARE_STUB(6);
DECLARE_STUB(7);
DECLARE_STUB(8);
DECLARE_STUB(9);
DECLARE_STUB(10);
DECLARE_STUB(11);
DECLARE_STUB(12);
DECLARE_STUB(13);
DECLARE_STUB(14);
DECLARE_STUB(15);
DECLARE_STUB(16);
DECLARE_STUB(17);
DECLARE_STUB(18);
DECLARE_STUB(19);
DECLARE_STUB(20);
DECLARE_STUB(21);
DECLARE_STUB(22);
DECLARE_STUB(23);
DECLARE_STUB(24);
DECLARE_STUB(25);
DECLARE_STUB(26);
DECLARE_STUB(27);
DECLARE_STUB(28);
DECLARE_STUB(29);
DECLARE_STUB(30);
DECLARE_STUB(31);

#define STUB_ENTRY(vector) exception_stub_##vector

DECLARE_STUB(32);
DECLARE_STUB(33);
DECLARE_STUB(34);
DECLARE_STUB(35);
DECLARE_STUB(36);
DECLARE_STUB(37);
DECLARE_STUB(38);
DECLARE_STUB(39);
DECLARE_STUB(40);
DECLARE_STUB(41);
DECLARE_STUB(42);
DECLARE_STUB(43);
DECLARE_STUB(44);
DECLARE_STUB(45);
DECLARE_STUB(46);
DECLARE_STUB(47);

static void (*const exception_stubs[IDT_CPU_EXCEPTION_VECTORS])(void) = {
    STUB_ENTRY(0),  STUB_ENTRY(1),  STUB_ENTRY(2),  STUB_ENTRY(3),  STUB_ENTRY(4),  STUB_ENTRY(5),
    STUB_ENTRY(6),  STUB_ENTRY(7),  STUB_ENTRY(8),  STUB_ENTRY(9),  STUB_ENTRY(10), STUB_ENTRY(11),
    STUB_ENTRY(12), STUB_ENTRY(13), STUB_ENTRY(14), STUB_ENTRY(15), STUB_ENTRY(16), STUB_ENTRY(17),
    STUB_ENTRY(18), STUB_ENTRY(19), STUB_ENTRY(20), STUB_ENTRY(21), STUB_ENTRY(22), STUB_ENTRY(23),
    STUB_ENTRY(24), STUB_ENTRY(25), STUB_ENTRY(26), STUB_ENTRY(27), STUB_ENTRY(28), STUB_ENTRY(29),
    STUB_ENTRY(30), STUB_ENTRY(31)};

static void (*const irq_stubs[PIC_VECTORS_LEN])(void) = {
    STUB_ENTRY(32), STUB_ENTRY(33), STUB_ENTRY(34), STUB_ENTRY(35), STUB_ENTRY(36), STUB_ENTRY(37),
    STUB_ENTRY(38), STUB_ENTRY(39), STUB_ENTRY(40), STUB_ENTRY(41), STUB_ENTRY(42), STUB_ENTRY(43),
    STUB_ENTRY(44), STUB_ENTRY(45), STUB_ENTRY(46), STUB_ENTRY(47)};

void syscall_stub(void);

static idt_syscall_handler_t syscall_handler;
static idt_user_fault_handler_t user_fault_handler;
#ifdef CONFIG_VM86
static idt_user_fault_handler_t v86_fault_handler;
#endif
static idt_user_entry_handler_t user_entry_handler;
static idt_kernel_interrupt_handler_t kernel_interrupt_handler;
static idt_user_return_handler_t user_return_handler;

static void set_gate(size_t vector, void (*handler)(void), uint8_t type_and_attributes)
{
    uint32_t offset = (uint32_t) (uintptr_t) handler;

    idt_entries[vector].offset_low = (uint16_t) (offset & 0xFFFFU);
    idt_entries[vector].selector = GDT_SELECTOR_KERNEL_CODE;
    idt_entries[vector].reserved = 0;
    idt_entries[vector].type_and_attributes = type_and_attributes;
    idt_entries[vector].offset_high = (uint16_t) ((offset >> 16) & 0xFFFFU);
}

/*
 * What the error code and CR2 say, spelled out, so a page fault in the log
 * can be read without the Intel manual: what was attempted, whether a page
 * was there at all, from which ring, and which arena the address is in.
 */
void idt_report_page_fault(const TrapFrame *frame, uint32_t cr2)
{
    serial_write("PAGE_FAULT: cr2=");
    serial_write_hex8(cr2);
    serial_write((frame->error_code & PAGE_FAULT_WRITE) != 0 ? " access=write" : " access=read");
    serial_write((frame->error_code & PAGE_FAULT_PRESENT) != 0 ? " present=1" : " present=0");
    serial_write(" cpl=");
    serial_write_dec(trap_frame_from_v86(frame) ? 3U : frame->cs & 3U);
    serial_write(" region=");
    serial_write_line(vm_arena_name(cr2));
}

static void report_fault(const TrapFrame *frame)
{
    const char *mnemonic = "#UNKNOWN";

    /* The kernel faulted: nothing may run again, not even a tick's switch. */
    cpu_disable_interrupts();
    if (frame->vector < IDT_CPU_EXCEPTION_VECTORS) {
        mnemonic = exception_mnemonics[frame->vector];
    } else if (frame->vector - PIC_VECTOR_BASE < PIC_VECTORS_LEN) {
        mnemonic = "#IRQ";
    }

    serial_write("CPU_EXCEPTION: ");
    serial_write_line(mnemonic);

    serial_write("EIP: ");
    serial_write_hex8(frame->eip);
    serial_putc('\n');

    serial_write("ERROR_CODE: ");
    serial_write_hex8(frame->error_code);
    serial_putc('\n');

    if (frame->vector - PIC_VECTOR_BASE < PIC_VECTORS_LEN) {
        /* The line has been masked by now, and the controller's mask shows it cannot fire again. */
        uint32_t line = frame->vector - PIC_VECTOR_BASE;

        serial_write("IRQ_LINE: ");
        serial_write_dec(line);
        serial_write((pic_open_lines() & (1U << line)) == 0 ? " masked=1" : " masked=0");
        serial_write(" open=");
        serial_write_hex8(pic_open_lines());
        serial_putc('\n');
    }

    if (frame->vector == PAGE_FAULT_VECTOR) {
        uint32_t cr2 = cpu_read_cr2();

        serial_write("CR2: ");
        serial_write_hex8(cr2);
        serial_putc('\n');

        idt_report_page_fault(frame, cr2);
    }
}

void exception_handle(TrapFrame *frame, uint32_t cr2);

void exception_handle(TrapFrame *frame, uint32_t cr2)
{
    if (has_expected_vector && frame->vector == expected_vector) {
        has_expected_vector = false;
        expected_frame = *frame;
        has_expected_frame = true;

        return;
    }

    /*
     * The selector the CPU pushed says which ring was running, so a fault in
     * the kernel is never mistaken for a program's (protected-runtime spec
     * section 23, invariant 12).
     */
#ifdef CONFIG_VM86
    /* A fault in virtual-8086 mode is the monitor's, never the program's frames' (ADR-270). */
    if (trap_frame_from_v86(frame) && v86_fault_handler != NULL) {
        v86_fault_handler(frame, cr2);
        return;
    }
#endif

    if (trap_frame_from_user(frame) && user_fault_handler != NULL) {
        user_fault_handler(frame, cr2);
        return;
    }

    report_fault(frame);
    shutdown_fail();
}

void trap_dispatch(TrapFrame *frame);

/* The kernel lock taken, the thread's kernel code runs with interrupts on (ADR-351). */
static void enter_from_user(bool from_user)
{
    if (from_user && user_entry_handler != NULL) {
        user_entry_handler();
        cpu_enable_interrupts();
    }
}

/*
 * The one common way back to ring 3 (spec section 11.3): every entry from a
 * program that returns to it at all passes the end of this function. An
 * entry that is not an interrupt takes the kernel lock first (ADR-350), with
 * CR2 read before: taking it may let another thread run, and fault. The way
 * back starts with interrupts off again.
 */
void trap_dispatch(TrapFrame *frame)
{
    bool from_user = trap_frame_from_user(frame);

    if (frame->vector == IDT_SYSCALL_VECTOR && syscall_handler != NULL) {
        enter_from_user(from_user);
        syscall_handler(frame);
        cpu_disable_interrupts();
    } else if (irq_serve(frame)) {
        if (!from_user && kernel_interrupt_handler != NULL) {
            kernel_interrupt_handler();
        }
    } else {
        uint32_t cr2 = frame->vector == PAGE_FAULT_VECTOR ? cpu_read_cr2() : 0;

        enter_from_user(from_user);
        exception_handle(frame, cr2);
        cpu_disable_interrupts();
    }

    if (user_return_handler != NULL && from_user) {
        user_return_handler(frame);
    }
}

void idt_set_syscall_handler(idt_syscall_handler_t handler)
{
    syscall_handler = handler;
}

void idt_set_user_entry_handler(idt_user_entry_handler_t handler)
{
    user_entry_handler = handler;
}

void idt_set_kernel_interrupt_handler(idt_kernel_interrupt_handler_t handler)
{
    kernel_interrupt_handler = handler;
}

void idt_set_user_return_handler(idt_user_return_handler_t handler)
{
    user_return_handler = handler;
}

#ifdef CONFIG_VM86
void idt_set_v86_fault_handler(idt_user_fault_handler_t handler)
{
    v86_fault_handler = handler;
}

#endif

void idt_set_user_fault_handler(idt_user_fault_handler_t handler)
{
    user_fault_handler = handler;
}

void idt_init(void)
{
    memset(idt_entries, 0, sizeof(idt_entries));

    for (size_t vector = 0; vector < IDT_CPU_EXCEPTION_VECTORS; vector++) {
        set_gate(vector, exception_stubs[vector], GATE_INTERRUPT_RING0);
    }

    for (size_t line = 0; line < PIC_VECTORS_LEN; line++) {
        set_gate(PIC_VECTOR_BASE + line, irq_stubs[line], GATE_INTERRUPT_RING0);
    }

    /*
     * An interrupt gate rather than a trap gate, so interrupts stay off in
     * the kernel however the program's flags had them. Every other gate is
     * DPL 0, so an INT to any other vector from ring 3 is a #GP instead.
     */
    set_gate(IDT_SYSCALL_VECTOR, syscall_stub, GATE_INTERRUPT_RING3);

    IdtRegister idtr;
    idtr.limit = (uint16_t) (sizeof(idt_entries) - 1);
    idtr.base = (uint32_t) (uintptr_t) idt_entries;

    __asm__ __volatile__("lidt %0" : : "m"(idtr));
}

bool idt_is_installed(void)
{
    IdtRegister idtr;
    __asm__ __volatile__("sidt %0" : "=m"(idtr));

    return idtr.base == (uint32_t) (uintptr_t) idt_entries &&
           idtr.limit == (uint16_t) (sizeof(idt_entries) - 1);
}

void idt_expect_exception(uint32_t vector)
{
    expected_vector = vector;
    has_expected_vector = true;
    has_expected_frame = false;
}

bool idt_expected_frame(TrapFrame *frame_out)
{
    if (!has_expected_frame) {
        return false;
    }

    *frame_out = expected_frame;

    return true;
}
