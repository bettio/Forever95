/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include "cpu.h"
#include "segments.h"
#include "vmhost_fake.h"

static VmhostFake fake;
static CpuSegments segments;

/* Paragraphs and offsets, inside the segment and the megabyte only. */
static void test_linear(void)
{
    uint32_t linear = 0xDEADU;

    host_expect("0000:0000", cpu_linear(0x0000, 0x0000, 1, &linear));
    host_expect_u32("is 0", linear, 0);
    host_expect("1234:0010", cpu_linear(0x1234, 0x0010, 2, &linear));
    host_expect_u32("is 12350h", linear, 0x12350);
    host_expect("the megabyte's last byte", cpu_linear(0xFFFF, 0x000F, 1, &linear));
    host_expect_u32("is FFFFFh", linear, 0xFFFFF);
    host_expect("FFFF:0010, past the megabyte, refused", !cpu_linear(0xFFFF, 0x0010, 1, &linear));
    host_expect("a word across 1 MiB refused", !cpu_linear(0xFFFF, 0x000F, 2, &linear));
    host_expect("a word across the segment's end refused", !cpu_linear(0x1000, 0xFFFF, 2, &linear));
    host_expect("the segment's last byte", cpu_linear(0x1000, 0xFFFF, 1, &linear));
    host_expect("nothing at the segment's end", cpu_linear(0x1000, 0x10000, 0, &linear));
    host_expect("an offset past the segment refused", !cpu_linear(0x1000, 0x10001, 0, &linear));
}

/* Copies both ways, words low byte first, and a push down the guest's stack. */
static void test_copies(void)
{
    static const uint8_t bytes[] = {0x12, 0x34, 0x56};
    Vm vm;
    GuestRegs regs = {0};
    uint8_t back[3] = {0};
    uint16_t word = 0;

    vmhost_fake_start(&vm, &fake, NULL, 0);
    host_expect("written", cpu_write(&vm, 0x0100, 0x0002, bytes, sizeof(bytes)));
    host_expect_u32("at its linear address", fake.memory[0x1002], 0x12);
    host_expect("read back", cpu_read(&vm, 0x0100, 0x0002, back, sizeof(back)));
    host_expect_u32("the last byte too", back[2], 0x56);
    host_expect("a word", cpu_read16(&vm, 0x0100, 0x0002, &word));
    host_expect_u32("its low byte first", word, 0x3412);
    host_expect("a word written", cpu_write16(&vm, 0x0000, 0x0084, 0xF000));
    host_expect_u32("low byte", fake.memory[0x84], 0x00);
    host_expect_u32("high byte", fake.memory[0x85], 0xF0);
    host_expect("past the megabyte refused", !cpu_read(&vm, 0xFFFF, 0x0010, back, 1));

    regs.ss = 0x2000;
    regs.esp = 0x0000;
    host_expect("a push from SP 0", cpu_push16(&vm, &regs, 0xBEEF));
    host_expect_u32("SP wraps to FFFEh", regs.esp, 0xFFFE);
    host_expect_u32("the word at SS:FFFE", fake.memory[0x2FFFE] | (fake.memory[0x2FFFF] << 8),
                    0xBEEF);
}

static uint32_t served[8];
static uint32_t served_count;

static void note(uint32_t value)
{
    if (served_count < sizeof(served) / sizeof(served[0])) {
        served[served_count++] = value;
    }
}

static cpu_next_t on_interrupt(Vm *vm, uint8_t vector, GuestRegs *regs)
{
    (void) vm;
    note(0x100U | vector);
    note(regs->eip);

    return CpuGoOn;
}

static cpu_next_t on_port(Vm *vm, uint16_t port, GuestRegs *regs)
{
    (void) vm;
    (void) regs;
    note(0x20000U | port);

    return CpuGoOn;
}

static cpu_next_t on_halt(Vm *vm, GuestRegs *regs)
{
    (void) vm;
    (void) regs;
    note(0x30000U);

    return CpuGoOn;
}

static cpu_next_t on_fault(Vm *vm, const CpuEvent *event, GuestRegs *regs)
{
    (void) vm;
    (void) regs;
    note(0x40000U | event->vector);
    note(event->address);

    return CpuStop;
}

static const CpuCallouts recorded = {on_interrupt, on_port, on_halt, on_fault, NULL};

static cpu_next_t on_stopped(Vm *vm, uint32_t reason, GuestRegs *regs)
{
    (void) vm;
    note(0x50000U | reason);
    note(regs->eip);

    return CpuGoOn;
}

/* A timed step's stop goes to its callout with its reason; with none, the run goes on. */
static void test_stopped(void)
{
    static const VmhostFakeStep steps[] = {
        {CpuStepStopped, {CPU_STOPPED_DEADLINE, 0, 0}, 0x0110, NULL},
        {CpuStepStopped, {CPU_STOPPED_WINDOW, 0, 0}, 0x0112, NULL},
        {CpuStepFault, {6, 0, 0}, 0x0114, NULL},
    };
    static const CpuCallouts stopping = {on_interrupt, on_port, on_halt,
                                         on_fault,     NULL,    on_stopped};
    Vm vm;
    GuestRegs regs = {0};

    vmhost_fake_start(&vm, &fake, steps, sizeof(steps) / sizeof(steps[0]));
    vm.callouts = &stopping;
    served_count = 0;
    host_expect("ended by the fault", cpu_run(&vm, &regs));
    host_expect_u32("the deadline's stop", served[0], 0x50000U | CPU_STOPPED_DEADLINE);
    host_expect_u32("IP at the next instruction", served[1], 0x0110);
    host_expect_u32("the window's stop", served[2], 0x50000U | CPU_STOPPED_WINDOW);
    host_expect_u32("then the fault", served[4], 0x40006);

    vmhost_fake_start(&vm, &fake, steps, sizeof(steps) / sizeof(steps[0]));
    vm.callouts = &recorded;
    served_count = 0;
    host_expect("with no callout, still ended by the fault", cpu_run(&vm, &regs));
    host_expect_u32("the stops passed by", served[0], 0x40006);
    host_expect_u32("all three steps taken", fake.taken, 3);
}

/* Each event goes to its callout in turn, until one stops the run. */
static void test_run(void)
{
    static const VmhostFakeStep steps[] = {
        {CpuStepInterrupt, {0x21, 0, 0}, 0x0105, NULL},
        {CpuStepPort, {13, 0, 0x80}, 0x0107, NULL},
        {CpuStepHalt, {0, 0, 0}, 0x0108, NULL},
        {CpuStepFault, {14, 4, 0x100000}, 0x0109, NULL},
        {CpuStepInterrupt, {0x20, 0, 0}, 0x010B, NULL},
    };
    Vm vm;
    GuestRegs regs = {0};

    vmhost_fake_start(&vm, &fake, steps, sizeof(steps) / sizeof(steps[0]));
    vm.callouts = &recorded;
    served_count = 0;
    host_expect("stopped by a callout", cpu_run(&vm, &regs));
    host_expect_u32("six notes", served_count, 6);
    host_expect_u32("the interrupt and its vector", served[0], 0x121);
    host_expect_u32("IP past it", served[1], 0x0105);
    host_expect_u32("the port", served[2], 0x20080);
    host_expect_u32("the halt", served[3], 0x30000);
    host_expect_u32("the fault and its vector", served[4], 0x4000E);
    host_expect_u32("its address", served[5], 0x100000);
    host_expect_u32("the step after it not taken", fake.taken, 4);

    vmhost_fake_start(&vm, &fake, NULL, 0);
    host_expect("nothing to run: false", !cpu_run(&vm, &regs));
}

/* A protected-mode VM with an 8 KiB stack segment, SS:SP at its 4 KiB mark. */
static uint16_t protected_start(Vm *vm, GuestRegs *regs, const VmhostFakeStep *steps,
                                uint32_t count)
{
    uint16_t stack = 0;
    uint32_t base = 0;

    vmhost_fake_start_protected(vm, &fake, &segments, steps, count);
    if (vm->backend->memory_reserve(vm, 0x2000, &base) && cpu_selectors_alloc(vm, 1, &stack)) {
        CpuDescriptor descriptor = cpu_descriptor(base, 0x1FFF, CpuSegmentData16);

        (void) cpu_segments_set(vm, stack, 1, &descriptor);
    }
    regs->ss = stack;
    regs->esp = 0x00AB1000U;

    return stack;
}

/* RETF n: IP, then CS, then n bytes of arguments, ESP's high word left as it was. */
static void test_far_return(void)
{
    Vm vm;
    GuestRegs regs = {0};

    protected_start(&vm, &regs, NULL, 0);
    host_expect("the first argument", cpu_push16(&vm, &regs, 0x1111));
    host_expect("the second", cpu_push16(&vm, &regs, 0x2222));
    host_expect("the caller's CS", cpu_push16(&vm, &regs, 0x0017));
    host_expect("its IP", cpu_push16(&vm, &regs, 0x1234));
    host_expect("returned", cpu_far_return(&vm, &regs, 4));
    host_expect_u32("to its IP", regs.eip, 0x1234);
    host_expect_u32("in its CS", regs.cs, 0x0017);
    host_expect_u32("past both arguments, the high word kept", regs.esp, 0x00AB1000U);
}

static uint16_t seen[4];

/* The callee's first look at its stack. */
static void look(Vm *vm, GuestRegs *regs)
{
    for (uint32_t at = 0; at < 4; at++) {
        seen[at] = 0;
        (void) cpu_read16(vm, regs->ss, (regs->esp & 0xFFFFU) + 2U * at, &seen[at]);
    }
}

static cpu_run_t inner;
static uint32_t deepest;

/* Calls guest code again from inside an entry, as a window procedure's call would. */
static cpu_next_t entry_calls(Vm *vm, uint32_t index, GuestRegs *regs)
{
    GuestRegs nested = *regs;

    note(0x50000U | index);
    inner = cpu_call_far(vm, &nested, 0x0027, 0x0200, NULL, 0);

    return CpuGoOn;
}

/* Calls deeper at every entry, until the depth refuses one. */
static cpu_next_t entry_deeper(Vm *vm, uint32_t index, GuestRegs *regs)
{
    GuestRegs nested = *regs;

    (void) index;
    if (vm->depth > deepest) {
        deepest = vm->depth;
    }
    inner = cpu_call_far(vm, &nested, 0x0027, 0x0300, NULL, 0);

    return CpuGoOn;
}

/* The words as a Pascal caller pushes them, the return stub's address below, and the depth. */
static void test_call_far(void)
{
    static const VmhostFakeStep looked[] = {
        {CpuStepHalt, {0, 0, 0}, 0x0101, look},
        {CpuStepReturned, {0, 0, 0}, 0, NULL},
    };
    static const VmhostFakeStep nested[] = {
        {CpuStepEntry, {3, 0, 0}, 0x0102, NULL},
        {CpuStepFault, {0, 0, 0}, 0x0201, NULL},
        {CpuStepReturned, {0, 0, 0}, 0, NULL},
    };
    static VmhostFakeStep deep[2U * CPU_DEPTH_MAX];
    static const CpuCallouts calling = {on_interrupt, on_port, on_halt, on_fault, entry_calls};
    static const CpuCallouts going_deeper = {on_interrupt, on_port, on_halt, on_fault,
                                             entry_deeper};
    static const uint16_t words[] = {0x1111, 0x2222};
    Vm vm;
    GuestRegs regs = {0};
    CpuEntries back = {0, 0, 0, 0, 0};

    protected_start(&vm, &regs, looked, sizeof(looked) / sizeof(looked[0]));
    vm.callouts = &recorded;
    host_expect("no return stub yet: not run",
                cpu_call_far(&vm, &regs, 0x0027, 0x0100, words, 2) == CpuRunNotRun);
    host_expect("the return stub", cpu_entries_make(&vm, CPU_ENTRY_RETURN, 1, &back));
    host_expect_u32("named the Vm's", vm.return_cs, back.selector);
    vm.stack_ss = 0x1234;
    vm.stack_esp = 0x5678;
    host_expect("returned", cpu_call_far(&vm, &regs, 0x0027, 0x0100, words, 2) == CpuRunReturned);
    host_expect_u32("the stub's offset on top", seen[0], back.first_offset);
    host_expect_u32("its selector", seen[1], back.selector);
    host_expect_u32("the last word next", seen[2], 0x2222);
    host_expect_u32("the first word deepest", seen[3], 0x1111);
    host_expect_u32("in the callee's CS", regs.cs, 0x0027);
    host_expect_u32("depth back to 0", vm.depth, 0);
    host_expect_u32("where the guest's stack was, back", vm.stack_esp, 0x5678);

    protected_start(&vm, &regs, nested, sizeof(nested) / sizeof(nested[0]));
    vm.callouts = &calling;
    served_count = 0;
    inner = CpuRunNotRun;
    (void) cpu_entries_make(&vm, CPU_ENTRY_RETURN, 1, &back);
    host_expect("the outer call returned",
                cpu_call_far(&vm, &regs, 0x0027, 0x0100, NULL, 0) == CpuRunReturned);
    host_expect("the inner one stopped by its fault", inner == CpuRunStopped);
    host_expect_u32("entry 3 called", served[0], 0x50003);
    host_expect_u32("the fault inside it", served[1], 0x40000);
    host_expect_u32("every step taken", fake.taken, 3);

    for (uint32_t at = 0; at < CPU_DEPTH_MAX; at++) {
        deep[at].kind = CpuStepEntry;
        deep[CPU_DEPTH_MAX + at].kind = CpuStepReturned;
    }
    protected_start(&vm, &regs, deep, 2U * CPU_DEPTH_MAX);
    vm.callouts = &going_deeper;
    deepest = 0;
    (void) cpu_entries_make(&vm, CPU_ENTRY_RETURN, 1, &back);
    host_expect("the outermost returned",
                cpu_call_far(&vm, &regs, 0x0027, 0x0100, NULL, 0) == CpuRunReturned);
    host_expect_u32("as deep as allowed", deepest, CPU_DEPTH_MAX);
    host_expect("one more refused", inner == CpuRunReturned);
    host_expect_u32("every level came back", fake.taken, 2U * CPU_DEPTH_MAX);
}

/* A selector of @p kind over 64 KB of the arena from @p base; 0 when there is none. */
static uint16_t selector_of(Vm *vm, uint32_t base, cpu_segment_t kind)
{
    CpuDescriptor descriptor = cpu_descriptor(base, 0xFFFFU, kind);
    uint16_t selector = 0;

    if (!cpu_selectors_alloc(vm, 1, &selector) || !cpu_segments_set(vm, selector, 1, &descriptor)) {
        return 0;
    }

    return selector;
}

static uint32_t arena_dword(uint32_t at)
{
    return fake.arena[at] | ((uint32_t) fake.arena[at + 1U] << 8) |
           ((uint32_t) fake.arena[at + 2U] << 16) | ((uint32_t) fake.arena[at + 3U] << 24);
}

/*
 * A DPMI client's VM (ADR-336): what is a register's offset, count and
 * answer to a 32-bit client in protected mode, and to no one else.
 */
static void test_width(void)
{
    Vm vm;
    uint32_t reg = 0xAAAA5555U;

    vmhost_fake_start_protected(&vm, &fake, &segments, NULL, 0);
    host_expect("a protected-mode VM is 16-bit", !cpu_is_wide(&vm));
    host_expect_u32("so are its offsets", cpu_offset(&vm, 0x12345678), 0x5678);
    cpu_answer(&vm, &reg, 0x12340000);
    host_expect_u32("and what it is answered", reg, 0xAAAA0000U);
    vm.wide = true;
    host_expect("a 32-bit client's", cpu_is_wide(&vm));
    host_expect_u32("whole offsets", cpu_offset(&vm, 0x12345678), 0x12345678);
    cpu_answer(&vm, &reg, 0x12340000);
    host_expect_u32("whole answers", reg, 0x12340000);
    vm.mode = CpuModeReal;
    host_expect("not while it is in real mode", !cpu_is_wide(&vm));
    host_expect_u32("where offsets are 16 bits", cpu_offset(&vm, 0x12345678), 0x5678);
}

/* The stack pointer's width is SS's, the frame's the client's. */
static void test_wide_stack(void)
{
    Vm vm;
    GuestRegs regs = {0};
    uint32_t value = 0;
    uint16_t word = 0;

    vmhost_fake_start_protected(&vm, &fake, &segments, NULL, 0);

    uint16_t small = selector_of(&vm, VMHOST_FAKE_ARENA_BASE, CpuSegmentData16);
    uint16_t large = selector_of(&vm, VMHOST_FAKE_ARENA_BASE, CpuSegmentData32);

    host_expect("the Big bit of each", !cpu_segment_big(&vm, small) && cpu_segment_big(&vm, large));
    host_expect("of none", !cpu_segment_big(&vm, 0));

    regs.ss = small;
    regs.esp = 0xABCD0010U;
    host_expect("a word pushed", cpu_push(&vm, &regs, 0x11223344));
    host_expect_u32("SP down by 2, ESP's upper half as it was", regs.esp, 0xABCD000EU);
    host_expect_u32("its low half", arena_dword(0x0E), 0x3344);
    host_expect("popped", cpu_pop(&vm, &regs, &value));
    host_expect_u32("as a word", value, 0x3344);
    host_expect_u32("SP up again", regs.esp, 0xABCD0010U);

    vm.wide = true;
    host_expect("a doubleword on a 16-bit stack", cpu_push(&vm, &regs, 0x11223344));
    host_expect_u32("SP down by 4", regs.esp, 0xABCD000CU);
    host_expect_u32("whole", arena_dword(0x0C), 0x11223344);
    host_expect("a word stays a word", cpu_pop16(&vm, &regs, &word));
    host_expect_u32("the low one", word, 0x3344);
    host_expect_u32("SP by 2", regs.esp, 0xABCD000EU);

    regs.ss = large;
    regs.esp = 0x10010U;
    host_expect("past a Big stack's limit, refused", !cpu_push(&vm, &regs, 1));
    host_expect_u32("ESP as it was", regs.esp, 0x10010U);
    regs.esp = 0x10000U;
    host_expect("a push below its end", cpu_push(&vm, &regs, 0x55667788));
    host_expect_u32("ESP whole", regs.esp, 0xFFFCU);
    regs.esp = 0;
    host_expect("from ESP 0, refused", !cpu_push(&vm, &regs, 1));
    vm.wide = false;
    regs.esp = 0x100U;
    host_expect("a 16-bit client's word on a Big stack", cpu_push(&vm, &regs, 0xBEEF));
    host_expect_u32("ESP by 2", regs.esp, 0xFEU);

    vm.mode = CpuModeReal;
    host_expect("real mode has no Big segment", !cpu_segment_big(&vm, large));
}

/* A handler's frame by the client's width, and the far return that takes one back. */
static void test_interrupt_enter(void)
{
    Vm vm;
    GuestRegs regs = {0};

    vmhost_fake_start_protected(&vm, &fake, &segments, NULL, 0);
    regs.ss = selector_of(&vm, VMHOST_FAKE_ARENA_BASE, CpuSegmentData32);
    regs.cs = 0x0107;
    regs.eip = 0x00123456U;
    regs.eflags = 0x00040000U | CPU_FLAG_INTERRUPT | CPU_FLAG_TRAP | CPU_FLAG_CARRY;
    regs.esp = 0x1000;
    vm.wide = true;
    host_expect("entered", cpu_interrupt_enter(&vm, &regs, 0x010F, 0x89ABCDEFU));
    host_expect_u32("twelve bytes down", regs.esp, 0x1000 - 12);
    host_expect_u32("EIP", arena_dword(0x1000 - 12), 0x00123456U);
    host_expect_u32("CS", arena_dword(0x1000 - 8), 0x0107);
    host_expect_u32("the flags as they were", arena_dword(0x1000 - 4),
                    0x00040000U | CPU_FLAG_INTERRUPT | CPU_FLAG_TRAP | CPU_FLAG_CARRY);
    host_expect_u32("no interrupts and no steps in the handler", regs.eflags,
                    0x00040000U | CPU_FLAG_CARRY);
    host_expect("at its address", regs.cs == 0x010F && regs.eip == 0x89ABCDEFU);
    host_expect("a far return takes two of them", cpu_far_return(&vm, &regs, 4));
    host_expect("EIP and CS", regs.eip == 0x00123456U && regs.cs == 0x0107);
    host_expect_u32("the third dropped", regs.esp, 0x1000);

    vm.wide = false;
    regs.eflags = 0x3202;
    host_expect("a 16-bit client's", cpu_interrupt_enter(&vm, &regs, 0x010F, 0x5678));
    host_expect_u32("six bytes down", regs.esp, 0x1000 - 6);
    host_expect_u32("IP and CS, words", arena_dword(0x1000 - 6), 0x01073456U);
    regs.esp = 2;
    host_expect("no room for the frame", !cpu_interrupt_enter(&vm, &regs, 0x010F, 0));
}

/* The host's own structures, by paragraph while the client's code reads by selector. */
static void test_low(void)
{
    static const uint8_t bytes[] = {0x21, 0x43};
    Vm vm;
    uint16_t word = 0;
    uint8_t back[2] = {0};

    vmhost_fake_start_protected(&vm, &fake, &segments, NULL, 0);
    vm.low = true;
    host_expect("written at a paragraph", cpu_low_write(&vm, 0x0100, 2, bytes, sizeof(bytes)));
    host_expect_u32("of the megabyte", fake.memory[0x1002], 0x21);
    host_expect("read", cpu_low_read(&vm, 0x0100, 2, back, sizeof(back)) && back[1] == 0x43);
    host_expect("a word", cpu_low_read16(&vm, 0x0100, 2, &word) && word == 0x4321);
    host_expect("a word written", cpu_low_write16(&vm, 0x0040, 0x6C, 0xBEEF));
    host_expect_u32("where the BIOS's is", fake.memory[0x46C] | (fake.memory[0x46D] << 8), 0xBEEF);
    host_expect("the same by selector refused", !cpu_read16(&vm, 0x0040, 0x6C, &word));

    /* A VM with no low megabyte, a 16-bit Windows program's: its host's own is by selector too. */
    vm.low = false;

    uint16_t own = selector_of(&vm, VMHOST_FAKE_ARENA_BASE + 0x100U, CpuSegmentData16);

    host_expect("by selector where there is no megabyte", cpu_low_write16(&vm, own, 4, 0x1234));
    host_expect_u32("in the arena", fake.arena[0x104] | (fake.arena[0x105] << 8), 0x1234);
    host_expect("and back", cpu_low_read16(&vm, own, 4, &word) && word == 0x1234);
}

void test_vmhost_cpu(void)
{
    test_stopped();
    test_linear();
    test_copies();
    test_run();
    test_far_return();
    test_call_far();
    test_width();
    test_wide_stack();
    test_interrupt_enter();
    test_low();
}
