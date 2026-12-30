/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * What ended a run of a DPMI client's protected-mode code (ADR-336): the
 * processor's one fault told apart by the instruction it stopped at, in a
 * 16-bit and in a Big code segment; CLI, STI and the instruction after it;
 * the POPF that gives the interrupts back, and all that does not (ADR-719);
 * what the host passes over; and the faults that stay faults.
 */

#include "host_test.h"

#include "protected.h"
#include "segments.h"
#include "vmhost_fake.h"

#define GENERAL_PROTECTION 13U
#define DEBUG_EXCEPTION 1U
#define PAGE_FAULT 14U
#define CODE_AT VMHOST_FAKE_ARENA_BASE
#define START 0x100U
#define STACK 0x800U
/* As a PUSHF has them that runs with the trap flag set. */
#define FLAGS_PUSHED 0x0346U

static VmhostFake protected_fake;
static CpuSegments protected_segments;
static Vm protected_vm;
static GuestRegs protected_regs;
static CpuEvent protected_event;
static cpu_step_t protected_step;

/* A client whose code segment is Big or not, the bytes at its CS:EIP, and the fault they raised. */
static void raised(bool big, const uint8_t *bytes, uint32_t count, uint32_t vector, uint32_t error)
{
    CpuDescriptor code =
        cpu_descriptor(CODE_AT, 0xFFFFU, big ? CpuSegmentCode32 : CpuSegmentCode16);
    uint16_t selector = 0;

    vmhost_fake_start_protected(&protected_vm, &protected_fake, &protected_segments, NULL, 0);
    protected_vm.low = true;
    protected_vm.wide = big;
    host_expect("a code segment", cpu_selectors_alloc(&protected_vm, 1, &selector) &&
                                      cpu_segments_set(&protected_vm, selector, 1, &code));
    for (uint32_t at = 0; at < count; at++) {
        protected_fake.arena[START + at] = bytes[at];
    }
    protected_regs = (GuestRegs) {0};
    protected_regs.cs = selector;
    protected_regs.eip = START;
    protected_regs.edx = 0xABCD03C9U;
    protected_regs.eflags = CPU_FLAG_INTERRUPT | CPU_FLAG_CARRY;
    protected_event = (CpuEvent) {vector, error, 0x1234U};
    protected_step = CpuStepFault;
}

static bool ended(bool window)
{
    return protected_ended(&protected_vm, &protected_regs, &protected_event, window,
                           &protected_step);
}

static void test_events(bool big)
{
    static const uint8_t int21[] = {0xCD, 0x21};
    static const uint8_t int3[] = {0xCC};
    static const uint8_t into[] = {0xCE};
    static const uint8_t hlt[] = {0xF4};
    static const uint8_t out_dx[] = {0xEE};
    static const uint8_t in_wide[] = {0x66, 0xE5, 0x60};

    raised(big, int21, sizeof(int21), GENERAL_PROTECTION, 0x21U * 8U + 2U);
    host_expect("INT 21h ends the step", ended(false));
    host_expect_u32("as an interrupt", protected_step, CpuStepInterrupt);
    host_expect_u32("its vector", protected_event.vector, 0x21);
    host_expect_u32("EIP past it", protected_regs.eip, START + 2U);

    raised(big, int3, sizeof(int3), GENERAL_PROTECTION, 3U * 8U + 2U);
    host_expect("INT 3's one byte", ended(false) && protected_step == CpuStepInterrupt &&
                                        protected_event.vector == 3 &&
                                        protected_regs.eip == START + 1U);
    raised(big, into, sizeof(into), GENERAL_PROTECTION, 4U * 8U + 2U);
    host_expect("INTO", ended(false) && protected_step == CpuStepInterrupt &&
                            protected_event.vector == 4 && protected_regs.eip == START + 1U);

    raised(big, hlt, sizeof(hlt), GENERAL_PROTECTION, 0);
    host_expect("HLT, EIP past it",
                ended(false) && protected_step == CpuStepHalt && protected_regs.eip == START + 1U);

    raised(big, out_dx, sizeof(out_dx), GENERAL_PROTECTION, 0);
    host_expect("OUT DX, EIP at it",
                ended(false) && protected_step == CpuStepPort && protected_regs.eip == START);
    host_expect_u32("DX's port", protected_event.address, 0x3C9);
    raised(big, in_wide, sizeof(in_wide), GENERAL_PROTECTION, 0);
    host_expect("IN from a port it names",
                ended(false) && protected_step == CpuStepPort && protected_event.address == 0x60);
}

static void test_faults(void)
{
    static const uint8_t store[] = {0x89, 0x07};
    static const uint8_t cut[] = {0xCD};
    static const uint8_t ud2[] = {0x0F, 0x0B};
    static const uint8_t lgdt[] = {0x0F, 0x01, 0x17};
    static const uint8_t cli[] = {0xFA};

    raised(true, store, sizeof(store), GENERAL_PROTECTION, 0);
    host_expect("a bad access stays a fault", ended(false) && protected_step == CpuStepFault);
    host_expect_u32("its vector", protected_event.vector, GENERAL_PROTECTION);
    host_expect_u32("EIP at it", protected_regs.eip, START);

    raised(true, store, sizeof(store), GENERAL_PROTECTION, 0x1234);
    host_expect("with its error code", ended(false) && protected_event.error == 0x1234);
    raised(true, cut, sizeof(cut), GENERAL_PROTECTION, 0);
    protected_regs.eip = 0xFFFFU;
    protected_fake.arena[0xFFFF] = 0xCD;
    host_expect("an instruction cut by its segment's end",
                ended(false) && protected_step == CpuStepFault);
    raised(false, ud2, sizeof(ud2), 6, 0);
    host_expect("an invalid opcode",
                ended(false) && protected_step == CpuStepFault && protected_event.vector == 6);
    raised(true, lgdt, sizeof(lgdt), GENERAL_PROTECTION, 0);
    host_expect("LGDT", ended(false) && protected_step == CpuStepFault);
    raised(true, cli, sizeof(cli), PAGE_FAULT, 4);
    host_expect("a page fault, whatever is there", ended(false) && protected_step == CpuStepFault &&
                                                       protected_event.address == 0x1234);
    raised(true, cli, sizeof(cli), DEBUG_EXCEPTION, 0);
    host_expect("a step of the guest's own", ended(false) && protected_step == CpuStepFault &&
                                                 protected_event.vector == DEBUG_EXCEPTION);

    raised(true, cli, sizeof(cli), CPU_STOPPED_DEADLINE, 0);
    protected_step = CpuStepStopped;
    host_expect("a deadline stays one", ended(true) && protected_step == CpuStepStopped &&
                                            protected_event.vector == CPU_STOPPED_DEADLINE);
}

static void test_interrupt_flag(void)
{
    static const uint8_t cli[] = {0xFA};
    static const uint8_t sti[] = {0xFB, 0x90};
    static const uint8_t sti_twice[] = {0xFB, 0xFB};

    raised(true, cli, sizeof(cli), GENERAL_PROTECTION, 0);
    host_expect("CLI goes on", !ended(false));
    host_expect_u32("past it", protected_regs.eip, START + 1U);
    host_expect_u32("the flag off, the others kept", protected_regs.eflags, CPU_FLAG_CARRY);

    raised(true, sti, sizeof(sti), GENERAL_PROTECTION, 0);
    protected_regs.eflags = 0;
    host_expect("STI goes on where no one waits", !ended(false));
    host_expect_u32("the flag on", protected_regs.eflags, CPU_FLAG_INTERRUPT);
    host_expect("nothing to come", !protected_vm.shadow);

    raised(true, sti, sizeof(sti), GENERAL_PROTECTION, 0);
    protected_regs.eflags = 0;
    host_expect("with a window asked, one instruction more", !ended(true));
    host_expect_u32("stepped", protected_regs.eflags, CPU_FLAG_INTERRUPT | CPU_FLAG_TRAP);
    protected_event = (CpuEvent) {DEBUG_EXCEPTION, 0, 0};
    protected_regs.eip = START + 2U;
    host_expect("then the window", ended(true));
    host_expect_u32("a stop", protected_step, CpuStepStopped);
    host_expect_u32("for it", protected_event.vector, CPU_STOPPED_WINDOW);
    host_expect_u32("the trap flag gone", protected_regs.eflags, CPU_FLAG_INTERRUPT);

    raised(true, sti_twice, sizeof(sti_twice), GENERAL_PROTECTION, 0);
    protected_regs.eflags = 0;
    host_expect("a second STI after the first", !ended(true));
    protected_event = (CpuEvent) {GENERAL_PROTECTION, 0, 0};
    host_expect("opens the window itself", ended(true));
    host_expect_u32("a stop", protected_step, CpuStepStopped);
    host_expect_u32("past both", protected_regs.eip, START + 2U);
    host_expect_u32("no trap flag", protected_regs.eflags, CPU_FLAG_INTERRUPT);

    raised(true, sti, sizeof(sti), GENERAL_PROTECTION, 0);
    protected_regs.eflags = CPU_FLAG_TRAP;
    host_expect("a guest that steps itself", ended(true));
    host_expect_u32("gets the window at once", protected_step, CpuStepStopped);
    host_expect_u32("and keeps its flag", protected_regs.eflags,
                    CPU_FLAG_INTERRUPT | CPU_FLAG_TRAP);

    /* The deadline comes in the instruction after STI: the trap flag was the host's. */
    raised(true, sti, sizeof(sti), GENERAL_PROTECTION, 0);
    protected_regs.eflags = 0;
    (void) ended(true);
    protected_step = CpuStepStopped;
    protected_event = (CpuEvent) {CPU_STOPPED_DEADLINE, 0, 0};
    host_expect("the deadline meanwhile", ended(true));
    host_expect_u32("takes it back", protected_regs.eflags, CPU_FLAG_INTERRUPT);
}

/* Bytes that begin with a PUSHF and a CLI, up to that CLI, on a stack that has the flags. */
static void at_cli(bool big, const uint8_t *bytes, uint32_t count)
{
    CpuDescriptor stack =
        cpu_descriptor(CODE_AT, 0xFFFFU, big ? CpuSegmentData32 : CpuSegmentData16);
    uint16_t selector = 0;

    raised(big, bytes, count, GENERAL_PROTECTION, 0);
    host_expect("a stack", cpu_selectors_alloc(&protected_vm, 1, &selector) &&
                               cpu_segments_set(&protected_vm, selector, 1, &stack));
    protected_vm.popf_restores = true;
    protected_regs.ss = selector;
    protected_regs.esp = STACK;
    protected_regs.eip = START + 1U;
    protected_regs.eflags = CPU_FLAG_INTERRUPT;
}

/* Whether the next run is of one instruction alone, as each is while the host looks for a POPF. */
static bool steps(void)
{
    uint32_t before = protected_regs.eflags;

    protected_begins(&protected_vm, &protected_regs);
    host_expect_u32("the host sees no trap flag of its own", before & CPU_FLAG_TRAP, 0);

    return (protected_regs.eflags & CPU_FLAG_TRAP) != 0;
}

/* One instruction runs, up to @p eip with the stack at @p esp; whether it ended the run. */
static bool stepped(uint32_t eip, uint32_t esp, bool window)
{
    host_expect("a step", steps());
    protected_regs.eip = eip;
    protected_regs.esp = esp;
    protected_step = CpuStepFault;
    protected_event = (CpuEvent) {.vector = DEBUG_EXCEPTION};

    return ended(window);
}

/* The interrupts, and whether the host has stopped looking for the POPF. */
static void left_with(const char *what, uint32_t interrupts)
{
    host_expect_u32(what, protected_regs.eflags & CPU_FLAG_INTERRUPT, interrupts);
    host_expect("no more steps", !steps());
}

static void test_popf(bool big)
{
    static const uint8_t section[] = {0x9C, 0xFA, 0x90, 0x9D, 0x90};
    static const uint8_t prefixed[] = {0x66, 0x9C, 0xFA, 0x66, 0x9D, 0x90};
    static const uint8_t nested[] = {0x9C, 0xFA, 0x9C, 0xFA, 0x9D, 0x9D, 0x90};
    uint16_t pushed = 0;

    at_cli(big, section, sizeof(section));
    host_expect("the CLI goes on", !ended(true));
    host_expect_u32("the interrupts off", protected_regs.eflags, 0);
    (void) cpu_write16(&protected_vm, protected_regs.ss, STACK, FLAGS_PUSHED);
    host_expect("the NOP too", !stepped(START + 3U, STACK, true));
    host_expect_u32("and nothing else", protected_regs.eflags, 0);
    host_expect("nor on the stack", cpu_read16(&protected_vm, protected_regs.ss, STACK, &pushed) &&
                                        pushed == FLAGS_PUSHED);
    host_expect("again a step", steps());
    protected_step = CpuStepStopped;
    protected_event = (CpuEvent) {CPU_STOPPED_DEADLINE, 0, 0};
    host_expect("a deadline before the POPF is one",
                ended(true) && protected_step == CpuStepStopped &&
                    protected_event.vector == CPU_STOPPED_DEADLINE && protected_regs.eflags == 0);
    host_expect("the POPF ends the run for who waits", stepped(START + 4U, STACK + 4U, true));
    host_expect_u32("a stop", protected_step, CpuStepStopped);
    host_expect_u32("for the window", protected_event.vector, CPU_STOPPED_WINDOW);
    host_expect_u32("the interrupts on", protected_regs.eflags, CPU_FLAG_INTERRUPT);
    protected_regs.eflags = 0;
    protected_regs.esp = STACK - 8U;
    host_expect("the handler of one that came runs freely", !steps());

    at_cli(big, prefixed, sizeof(prefixed));
    protected_regs.eip = START + 2U;
    host_expect("where nobody waits", !ended(false) && !stepped(START + 5U, STACK + 2U, false));
    left_with("they are on as well", CPU_FLAG_INTERRUPT);

    /* The inner CLI has nothing to turn off, so the inner POPF nothing to give back. */
    at_cli(big, nested, sizeof(nested));
    (void) ended(true);
    (void) cpu_write16(&protected_vm, protected_regs.ss, STACK - 4U, FLAGS_PUSHED);
    host_expect("a PUSHF inside", !stepped(START + 3U, STACK - 4U, true));
    host_expect("pushes the program's flags",
                cpu_read16(&protected_vm, protected_regs.ss, STACK - 4U, &pushed) &&
                    pushed == (FLAGS_PUSHED & ~CPU_FLAG_TRAP));
    host_expect("a CLI inside", steps());
    protected_event = (CpuEvent) {GENERAL_PROTECTION, 0, 0};
    host_expect("goes on", !ended(true) && protected_regs.eip == START + 4U);
    host_expect("its POPF", !stepped(START + 5U, STACK, true));
    host_expect_u32("gives nothing back", protected_regs.eflags, 0);
    host_expect("the outer one does", stepped(START + 6U, STACK + 4U, true));
    left_with("at last", CPU_FLAG_INTERRUPT);
}

/* The same start, and no POPF for its flags: the interrupts stay off, as on Windows 95. */
static void test_no_popf(void)
{
    static const uint8_t section[] = {0x9C, 0xFA, 0x90, 0x9D, 0x90};
    static const uint8_t popped[] = {0x9C, 0xFA, 0x58, 0x50, 0x9D, 0x90};
    static const uint8_t other[] = {0x90, 0xFA, 0x90, 0x9D, 0x90};
    static const uint8_t sti[] = {0x9C, 0xFA, 0xFB, 0x9D, 0x90};

    at_cli(true, section, sizeof(section));
    protected_vm.popf_restores = false;
    host_expect("as the user may want it", !ended(true));
    left_with("off for good", 0);

    at_cli(true, other, sizeof(other));
    host_expect("a CLI by itself", !ended(true));
    left_with("is only one", 0);

    at_cli(true, section, sizeof(section));
    protected_regs.eflags = 0;
    host_expect("the interrupts off before", !ended(true));
    left_with("nobody turned them off here", 0);

    at_cli(true, section, sizeof(section));
    protected_regs.eflags = CPU_FLAG_INTERRUPT | CPU_FLAG_TRAP;
    host_expect("a guest that steps itself", !ended(true));
    protected_begins(&protected_vm, &protected_regs);
    host_expect_u32("keeps its flag", protected_regs.eflags, CPU_FLAG_TRAP);
    protected_event = (CpuEvent) {.vector = DEBUG_EXCEPTION};
    host_expect("and gets its steps", ended(true) && protected_step == CpuStepFault);

    at_cli(true, popped, sizeof(popped));
    (void) ended(true);
    host_expect("a POP takes the flags", !stepped(START + 3U, STACK + 4U, true));
    left_with("which gives nothing back", 0);

    at_cli(true, section, sizeof(section));
    (void) ended(true);
    host_expect("a step", steps());
    protected_regs.ss = 0;
    protected_event = (CpuEvent) {.vector = DEBUG_EXCEPTION};
    host_expect("another stack", !ended(true));
    left_with("has none of them", 0);

    at_cli(true, section, sizeof(section));
    (void) ended(true);
    protected_regs.esp = STACK - 8U;
    host_expect("a POPF further down",
                !stepped(START + 3U, STACK - 8U, true) && !stepped(START + 4U, STACK - 4U, true));
    host_expect_u32("finds others", protected_regs.eflags, 0);
    host_expect("while these are still looked for", steps());

    at_cli(true, sti, sizeof(sti));
    (void) ended(false);
    host_expect("an STI", steps());
    protected_event = (CpuEvent) {GENERAL_PROTECTION, 0, 0};
    host_expect("goes on", !ended(false));
    left_with("with them on by itself", CPU_FLAG_INTERRUPT);

    at_cli(true, section, sizeof(section));
    (void) ended(true);
    for (uint32_t i = 0; i < 256U; i++) {
        host_expect("a long way", !stepped(START + 2U, STACK, true));
    }
    left_with("is left as it is on Windows 95", 0);
}

/* An INT on the way to the POPF: who serves it finds no trap flag, and the way goes on behind it.
 */
static void test_popf_after_int(void)
{
    static const uint8_t bytes[] = {0x9C, 0xFA, 0xCD, 0x21, 0x9D, 0x90};

    at_cli(true, bytes, sizeof(bytes));
    (void) ended(true);
    host_expect("a step", steps());
    protected_event = (CpuEvent) {.vector = GENERAL_PROTECTION, .error = 0x21U * 8U + 2U};
    host_expect("the INT is served",
                ended(true) && protected_step == CpuStepInterrupt && protected_regs.eflags == 0);
    host_expect("then the POPF", stepped(START + 5U, STACK + 4U, true));
    left_with("gives them back", CPU_FLAG_INTERRUPT);
}

static void test_passed_over(void)
{
    static const uint8_t passed[][3] = {{0x0F, 0x06, 0x90},
                                        {0x0F, 0x09, 0x90},
                                        {0x0F, 0x20, 0xC0},
                                        {0x0F, 0x22, 0xD8},
                                        {0x0F, 0x23, 0xF8}};
    static const uint32_t lengths[] = {2, 2, 3, 3, 3};

    for (uint32_t at = 0; at < sizeof(lengths) / sizeof(lengths[0]); at++) {
        raised(at % 2U != 0, passed[at], sizeof(passed[at]), GENERAL_PROTECTION, 0);
        protected_regs.eax = 0x55AA55AAU;
        host_expect("the host passes over it", !ended(false));
        host_expect_u32("EIP past it", protected_regs.eip, START + lengths[at]);
        host_expect_u32("a register read left as it was", protected_regs.eax, 0x55AA55AAU);
    }
}

/* A 16-bit code segment's IP wraps; a Big one's EIP is whole. */
static void test_ends(void)
{
    static const uint8_t cli[] = {0xFA};

    raised(false, cli, sizeof(cli), GENERAL_PROTECTION, 0);
    protected_fake.arena[0xFFFF] = 0xFA;
    protected_regs.eip = 0xFFFFU;
    host_expect("CLI in a segment's last byte", !ended(false));
    host_expect_u32("IP wraps", protected_regs.eip, 0);
    raised(true, cli, sizeof(cli), GENERAL_PROTECTION, 0);
    protected_fake.arena[0xFFFF] = 0xFA;
    protected_regs.eip = 0xFFFFU;
    host_expect("in a Big one", !ended(false));
    host_expect_u32("EIP goes on", protected_regs.eip, 0x10000);
}

void test_vmhost_protected(void)
{
    test_events(false);
    test_events(true);
    test_faults();
    test_interrupt_flag();
    test_popf(false);
    test_popf(true);
    test_no_popf();
    test_popf_after_int();
    test_passed_over();
    test_ends();
}
