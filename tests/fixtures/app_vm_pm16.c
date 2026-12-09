/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * ADR-276: the VM host's native backend, linked in from programs/vmhost, run
 * from 16-bit code of this fixture's own on the process's LDT. The code calls
 * the host through entry stubs, by each convention a Win16 entry has: Pascal,
 * register-based, cdecl, an entry that calls back into 16-bit code, Catch
 * and Throw, one that frees a selector the code holds, and one that stops
 * the run. Then its faults: a raw INT 21h and INT 2Fh, CLI and STI against
 * the virtual interrupt flag, ports, HLT, INT 3, a raw INT 21h two levels
 * deep that must land below the outer level's frames, a divide error that
 * stops its run, and a stack too short for an entry's call. Each check is a
 * bit of the exit code (ADR-029).
 */

#include "app_checks.h"
#include "cpu.h"
#include "pm16.h"
#include "segments.h"
#include "win32.h"

/* Where the 16-bit code keeps what it saw, in its data segment. */
#define D_TABLE 0x00U
#define D_ADD 0x40U
#define D_ADD_SP 0x42U
#define D_CARRY 0x44U
#define D_ES 0x46U
#define D_BX 0x48U
#define D_CDECL 0x4AU
#define D_CDECL_SP 0x4CU
#define D_NESTED 0x4EU
#define D_CAUGHT 0x50U
#define D_THROWN 0x52U
#define D_NULLED 0x54U
#define D_DONE 0x56U
#define D_INT21 0x58U
#define D_INT2F 0x5AU
#define D_IN61 0x5CU
#define D_IN21 0x5DU
#define D_DEEP 0x5EU
#define D_SCRATCH 0x7EU
#define DATA16_SIZE 0x100U
#define STACK16_SIZE 0x800U

#define ENTRY_ADD 1U
#define ENTRY_REGISTER 2U
#define ENTRY_CDECL 3U
#define ENTRY_NESTED 4U
#define ENTRY_CATCH 5U
#define ENTRY_THROW 6U
#define ENTRY_STOP 7U
#define ENTRY_FREE 8U
#define ENTRY_REPORT_IF 9U
#define ENTRY_DEEP 10U
#define ENTRY_COUNT 10U
#define CANARY_WORDS 64U

/*
 * The 16-bit code, in the data section, where check-i386's 32-bit reading
 * does not look; the processor runs it through an LDT code descriptor whose
 * base is code16. Its far calls go through DS's table of entries (4 bytes
 * each, entry 1 at DS:4).
 */
__asm__(".data\n"
        ".p2align 4\n"
        ".globl _code16\n"
        "_code16:\n"
        ".code16\n"
        ".globl _main16\n"
        "_main16:\n"
        "    movw %sp, %si\n"
        "    pushw $30\n"
        "    pushw $12\n"
        "    lcall *4\n"
        "    movw %ax, 0x40\n"
        "    movw %sp, %di\n"
        "    subw %si, %di\n"
        "    movw %di, 0x42\n"
        "    clc\n"
        "    lcall *8\n"
        "    movw $0, %ax\n"
        "    adcw $0, %ax\n"
        "    movw %ax, 0x44\n"
        "    movw %es, 0x46\n"
        "    movw %bx, 0x48\n"
        "    movw %sp, %si\n"
        "    pushw $0x55\n"
        "    lcall *12\n"
        "    addw $2, %sp\n"
        "    movw %ax, 0x4A\n"
        "    movw %sp, %di\n"
        "    subw %si, %di\n"
        "    movw %di, 0x4C\n"
        "    lcall *16\n"
        "    movw %ax, 0x4E\n"
        "    pushw %ds\n"
        "    pushw $0x80\n"
        "    lcall *20\n"
        "    cmpw $0, %ax\n"
        "    jne 1f\n"
        "    movw %ax, 0x50\n"
        "    pushw %ds\n"
        "    pushw $0x80\n"
        "    pushw $9\n"
        "    lcall *24\n"
        "    movw $0xDEAD, 0x52\n"
        "1:  movw %ax, 0x52\n"
        "    movw 0x7E, %es\n"
        "    lcall *32\n"
        "    movw %es, 0x54\n"
        "    movw $0x5A5A, 0x56\n"
        "    lcall *28\n"
        "2:  jmp 2b\n"
        ".globl _inner16\n"
        "_inner16:\n"
        "    pushw %bp\n"
        "    movw %sp, %bp\n"
        "    pushw 6(%bp)\n"
        "    pushw $100\n"
        "    lcall *4\n"
        "    popw %bp\n"
        "    lret $2\n"
        ".globl _faults16\n"
        "_faults16:\n"
        "    movw $0x3000, %ax\n"
        "    int $0x21\n"
        "    movw %ax, 0x58\n"
        "    movw $0x1600, %ax\n"
        "    int $0x2f\n"
        "    movw %ax, 0x5A\n"
        "    cli\n"
        "    lcall *36\n"
        "    sti\n"
        "    lcall *36\n"
        "    inb $0x61, %al\n"
        "    movb %al, 0x5C\n"
        "    movw $0x21, %dx\n"
        "    inb %dx, %al\n"
        "    movb %al, 0x5D\n"
        "    movb $0x55, %al\n"
        "    outb %al, $0x80\n"
        "    hlt\n"
        "    int3\n"
        "    lcall *40\n"
        "    movw %ax, 0x5E\n"
        "    lcall *28\n"
        "3:  jmp 3b\n"
        ".globl _deep16\n"
        "_deep16:\n"
        "    movw $0x3000, %ax\n"
        "    int $0x21\n"
        "    lret\n"
        ".globl _divide16\n"
        "_divide16:\n"
        "    movw $5, %ax\n"
        "    xorw %dx, %dx\n"
        "    xorw %cx, %cx\n"
        ".globl _div_at\n"
        "_div_at:\n"
        "    divw %cx\n"
        "4:  jmp 4b\n"
        ".globl _exhaust16\n"
        "_exhaust16:\n"
        "    pushw $1\n"
        "    pushw $2\n"
        "    lcall *4\n"
        "5:  jmp 5b\n"
        ".code32\n"
        ".globl _code16_end\n"
        "_code16_end:\n"
        ".text\n");

extern const uint8_t code16[];
extern const uint8_t main16[];
extern const uint8_t inner16[];
extern const uint8_t faults16[];
extern const uint8_t deep16[];
extern const uint8_t divide16[];
extern const uint8_t div_at[];
extern const uint8_t exhaust16[];
extern const uint8_t code16_end[];

static Vm vm;
static CpuSegments segments;
static GuestRegs start;
static uint8_t data16[DATA16_SIZE];
static uint8_t stack16[STACK16_SIZE];
static uint16_t code_selector;
static uint16_t data_selector;
static uint16_t stack_selector;
static uint16_t scratch_selector;
static uint16_t short_selector;

/* The thread block's flat stack field's address, as the backend keeps it. */
extern uint32_t pm16_field;

/* What the entries saw and did. */
static cpu_run_t nested_run;
static uint32_t add_depth;
static uint16_t catch_ss;
static uint32_t catch_sp;
static uint32_t catch_bp;
static uint32_t catch_si;
static uint32_t catch_di;
static uint16_t catch_ds;
static uint16_t catch_ip;
static uint16_t catch_cs;
static uint32_t stops;
static uint32_t breakpoints;
static uint32_t halts;
static uint32_t port_out;
static uint32_t flags_seen[2];
static uint32_t flags_count;
static cpu_run_t deep_run;
static bool canary_whole;
static uint32_t fault_vector;
static uint32_t fault_ip;
static uint16_t fault_cs;

void mainCRTStartup(void);

static uint16_t word_of(const uint8_t *bytes, uint32_t at)
{
    return (uint16_t) (bytes[at] | (bytes[at + 1] << 8));
}

static uint16_t argument(Vm *machine, const GuestRegs *regs, uint32_t at)
{
    uint16_t value = 0;

    (void) cpu_read16(machine, regs->ss, (regs->esp & 0xFFFFU) + at, &value);

    return value;
}

static void set_ax(GuestRegs *regs, uint16_t value)
{
    regs->eax = (regs->eax & 0xFFFF0000UL) | value;
}

static void copy_regs(GuestRegs *to, const GuestRegs *from)
{
    to->eax = from->eax;
    to->ebx = from->ebx;
    to->ecx = from->ecx;
    to->edx = from->edx;
    to->esi = from->esi;
    to->edi = from->edi;
    to->ebp = from->ebp;
    to->esp = from->esp;
    to->eip = from->eip;
    to->eflags = from->eflags;
    to->cs = from->cs;
    to->ss = from->ss;
    to->ds = from->ds;
    to->es = from->es;
    to->fs = from->fs;
    to->gs = from->gs;
}

static cpu_next_t on_entry(Vm *machine, uint32_t index, GuestRegs *regs)
{
    switch (index) {
    case ENTRY_ADD:
        /* add(a, b), Pascal: b nearest, a above it; the callee pops both. */
        if (machine->depth > add_depth) {
            add_depth = machine->depth;
        }
        set_ax(regs, (uint16_t) (argument(machine, regs, 6) + argument(machine, regs, 4)));
        return cpu_far_return(machine, regs, 4) ? CpuGoOn : CpuStop;
    case ENTRY_REGISTER:
        regs->eflags |= 1U;
        regs->es = data_selector;
        regs->ebx = (regs->ebx & 0xFFFF0000UL) | 0x1234U;
        return cpu_far_return(machine, regs, 0) ? CpuGoOn : CpuStop;
    case ENTRY_CDECL:
        set_ax(regs, argument(machine, regs, 4));
        return cpu_far_return(machine, regs, 0) ? CpuGoOn : CpuStop;
    case ENTRY_NESTED: {
        GuestRegs inner;
        uint16_t word = 7;

        copy_regs(&inner, regs);
        inner.ds = data_selector;
        nested_run = cpu_call_far(machine, &inner, code_selector,
                                  (uint16_t) (inner16 - code16), &word, 1);
        set_ax(regs, (uint16_t) inner.eax);
        return cpu_far_return(machine, regs, 0) ? CpuGoOn : CpuStop;
    }
    case ENTRY_CATCH:
        catch_ss = regs->ss;
        catch_sp = (regs->esp & 0xFFFFU) + 8U;
        catch_bp = regs->ebp;
        catch_si = regs->esi;
        catch_di = regs->edi;
        catch_ds = regs->ds;
        catch_ip = argument(machine, regs, 0);
        catch_cs = argument(machine, regs, 2);
        set_ax(regs, 0);
        return cpu_far_return(machine, regs, 4) ? CpuGoOn : CpuStop;
    case ENTRY_THROW: {
        uint16_t value = argument(machine, regs, 4);

        regs->ss = catch_ss;
        regs->esp = (regs->esp & 0xFFFF0000UL) | catch_sp;
        regs->ebp = catch_bp;
        regs->esi = catch_si;
        regs->edi = catch_di;
        regs->ds = catch_ds;
        regs->cs = catch_cs;
        regs->eip = catch_ip;
        set_ax(regs, value);
        return CpuGoOn;
    }
    case ENTRY_FREE:
        cpu_selectors_free(machine, scratch_selector, 1);
        return cpu_far_return(machine, regs, 0) ? CpuGoOn : CpuStop;
    case ENTRY_REPORT_IF:
        if (flags_count < 2) {
            flags_seen[flags_count++] = (regs->eflags & 0x0200U) != 0;
        }
        return cpu_far_return(machine, regs, 0) ? CpuGoOn : CpuStop;
    case ENTRY_DEEP: {
        /* Words the inner level's fault would overwrite if it landed above them. */
        volatile uint32_t canary[CANARY_WORDS];
        GuestRegs inner;

        for (uint32_t at = 0; at < CANARY_WORDS; at++) {
            canary[at] = 0xC0DE0000UL | at;
        }
        copy_regs(&inner, regs);
        deep_run =
            cpu_call_far(machine, &inner, code_selector, (uint16_t) (deep16 - code16), NULL, 0);
        canary_whole = true;
        for (uint32_t at = 0; at < CANARY_WORDS; at++) {
            if (canary[at] != (0xC0DE0000UL | at)) {
                canary_whole = false;
            }
        }
        set_ax(regs, (uint16_t) inner.eax);
        return cpu_far_return(machine, regs, 0) ? CpuGoOn : CpuStop;
    }
    case ENTRY_STOP:
    default:
        stops++;
        return CpuStop;
    }
}

/* DOS's version for INT 21h's 30h, as W1 measured it; Windows' 1600h on INT 2Fh; INT 3 counted. */
static cpu_next_t on_interrupt(Vm *machine, uint8_t vector, GuestRegs *regs)
{
    (void) machine;
    if (vector == 0x21 && ((regs->eax >> 8) & 0xFFU) == 0x30) {
        set_ax(regs, 0x0A07);
        return CpuGoOn;
    }
    if (vector == 0x2F && (regs->eax & 0xFFFFU) == 0x1600) {
        regs->eax = (regs->eax & ~0xFFUL) | 0x04U;
        return CpuGoOn;
    }
    if (vector == 3) {
        breakpoints++;
        return CpuGoOn;
    }

    return CpuStop;
}

/* IP at the instruction: the callee does it and moves past, as G3a's ports are served. */
static cpu_next_t on_port(Vm *machine, uint16_t port, GuestRegs *regs)
{
    uint8_t opcode = 0;

    (void) cpu_read(machine, regs->cs, regs->eip & 0xFFFFU, &opcode, 1);
    if (opcode == 0xE4 && port == 0x61) {
        regs->eax = (regs->eax & ~0xFFUL) | 0x30U;
    } else if (opcode == 0xEC && port == 0x21) {
        regs->eax = (regs->eax & ~0xFFUL) | 0xB8U;
    } else if (opcode == 0xE6 && port == 0x80) {
        port_out = 0x100U | (regs->eax & 0xFFU);
    } else {
        return CpuStop;
    }
    regs->eip = (regs->eip + (opcode == 0xEC ? 1U : 2U)) & 0xFFFFU;

    return CpuGoOn;
}

static cpu_next_t on_halt(Vm *machine, GuestRegs *regs)
{
    (void) machine;
    (void) regs;
    halts++;

    return CpuGoOn;
}

static cpu_next_t on_fault(Vm *machine, const CpuEvent *event, GuestRegs *regs)
{
    (void) machine;
    fault_vector = event->vector;
    fault_ip = regs->eip;
    fault_cs = regs->cs;

    return CpuStop;
}

static const CpuCallouts callouts = {
    .interrupt = on_interrupt,
    .port = on_port,
    .halt = on_halt,
    .fault = on_fault,
    .entry = on_entry,
};

static uint16_t segment_over(const void *base, uint32_t size, cpu_segment_t kind)
{
    uint16_t selector = 0;
    CpuDescriptor descriptor = cpu_descriptor((uint32_t) (uintptr_t) base, size - 1U, kind);

    if (!cpu_selectors_alloc(&vm, 1, &selector) ||
        !cpu_segments_set(&vm, selector, 1, &descriptor)) {
        return 0;
    }

    return selector;
}

/* A run of the 16-bit code from @p code, on @p stack at SP @p sp. */
static bool run_from(const uint8_t *code, uint16_t stack, uint32_t sp)
{
    start.cs = code_selector;
    start.eip = (uint32_t) (code - code16);
    start.ss = stack;
    start.esp = sp;
    start.ds = data_selector;
    start.es = data_selector;
    start.fs = 0;
    start.gs = 0;
    start.eflags = 0x0202U;

    return cpu_run(&vm, &start);
}

static uint32_t chain_head(void)
{
    uint32_t head;

    __asm__ __volatile__("movl %%fs:0, %0" : "=r"(head));

    return head;
}

void mainCRTStartup(void)
{
    CpuEntries entries;
    uint32_t bits = 0;

    if (!pm16_start(&vm, &segments)) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    vm.callouts = &callouts;
    code_selector = segment_over(code16, (uint32_t) (code16_end - code16), CpuSegmentCode16);
    data_selector = segment_over(data16, DATA16_SIZE, CpuSegmentData16);
    stack_selector = segment_over(stack16, STACK16_SIZE, CpuSegmentData16);
    scratch_selector = segment_over(data16, DATA16_SIZE, CpuSegmentData16);
    if (code_selector == 0 || data_selector == 0 || stack_selector == 0 || scratch_selector == 0 ||
        !cpu_entries_make(&vm, ENTRY_ADD, ENTRY_COUNT, &entries)) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    for (uint32_t at = 0; at < ENTRY_COUNT; at++) {
        uint32_t slot = D_TABLE + 4U * (ENTRY_ADD + at);
        uint32_t offset = entries.first_offset + entries.stride * at;

        data16[slot] = (uint8_t) offset;
        data16[slot + 1] = (uint8_t) (offset >> 8);
        data16[slot + 2] = (uint8_t) entries.selector;
        data16[slot + 3] = (uint8_t) (entries.selector >> 8);
    }
    data16[D_SCRATCH] = (uint8_t) scratch_selector;
    data16[D_SCRATCH + 1] = (uint8_t) (scratch_selector >> 8);

    uint32_t head = chain_head();

    bool ran = run_from(main16, stack_selector, STACK16_SIZE);

    if (word_of(data16, D_ADD) == 42 && word_of(data16, D_ADD_SP) == 0) {
        bits |= APP_PM16_PASCAL;
    }
    if (word_of(data16, D_CARRY) == 1 && word_of(data16, D_ES) == data_selector &&
        word_of(data16, D_BX) == 0x1234) {
        bits |= APP_PM16_REGISTER;
    }
    if (word_of(data16, D_CDECL) == 0x55 && word_of(data16, D_CDECL_SP) == 0) {
        bits |= APP_PM16_CDECL;
    }
    if (word_of(data16, D_NESTED) == 107 && nested_run == CpuRunReturned && add_depth == 1 &&
        vm.depth == 0) {
        bits |= APP_PM16_NESTED;
    }
    if (word_of(data16, D_CAUGHT) == 0 && word_of(data16, D_THROWN) == 9) {
        bits |= APP_PM16_CATCH;
    }
    if (word_of(data16, D_NULLED) == 0) {
        bits |= APP_PM16_NULLED;
    }
    if (ran && stops == 1 && word_of(data16, D_DONE) == 0x5A5A) {
        bits |= APP_PM16_STOPPED;
    }
    if (chain_head() == head && *(const uint32_t *) (uintptr_t) pm16_field == 0) {
        bits |= APP_PM16_RESTORED;
    }

    ran = run_from(faults16, stack_selector, STACK16_SIZE);
    if (ran && word_of(data16, D_INT21) == 0x0A07 && word_of(data16, D_INT2F) == 0x1604) {
        bits |= APP_PM16_INTERRUPTS;
    }
    if (flags_count == 2 && flags_seen[0] == 0 && flags_seen[1] == 1) {
        bits |= APP_PM16_FLAG;
    }
    if (data16[D_IN61] == 0x30 && data16[D_IN21] == 0xB8 && port_out == 0x155) {
        bits |= APP_PM16_PORTS;
    }
    if (halts == 1 && breakpoints == 1) {
        bits |= APP_PM16_HALT;
    }
    if (word_of(data16, D_DEEP) == 0x0A07 && deep_run == CpuRunReturned && canary_whole) {
        bits |= APP_PM16_DEEP;
    }

    fault_vector = 0xFFFFFFFFUL;
    ran = run_from(divide16, stack_selector, STACK16_SIZE);
    if (ran && fault_vector == 0 && fault_cs == code_selector &&
        fault_ip == (uint32_t) (div_at - code16)) {
        bits |= APP_PM16_DIVIDE;
    }

    /*
     * A stack whose SP leaves no room for the relay below an entry's call: the
     * relay's pushes wrap past its limit, into the rest of a reservation that
     * is never committed. A processor raises #SS there; QEMU, which checks no
     * data segment's limit, a page fault. Either stops the run, and the
     * process goes on.
     */
    void *short_stack = VirtualAlloc(0, 0x10000UL, MEM_RESERVE, PAGE_NOACCESS);

    if (short_stack != 0 && VirtualAlloc(short_stack, 0x1000UL, MEM_COMMIT, PAGE_READWRITE) != 0) {
        short_selector = segment_over(short_stack, 0x1000UL, CpuSegmentData16);
    }
    fault_vector = 0xFFFFFFFFUL;
    ran = short_selector != 0 && run_from(exhaust16, short_selector, 40);
    if (ran && (fault_vector == 12 || fault_vector == 14) && vm.depth == 0 &&
        chain_head() == head) {
        bits |= APP_PM16_EXHAUSTED;
    }

    ExitProcess(APP_CHECKS_STATUS(bits));
}
