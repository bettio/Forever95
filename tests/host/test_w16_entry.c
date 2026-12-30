/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <string.h>

#include "segments.h"
#include "vmhost_fake.h"
#include "w16_handlers.h"
#include "w16_host.h"

static VmhostFake fake;
static CpuSegments segments;
static W16Global global;
static W16Host host;
static Vm vm;
static char said[64];
static uint32_t says;

static uint32_t exits;
static uint32_t exit_code;
static uint32_t faults;

static void say(void *context, const char *name)
{
    (void) context;
    says++;
    strncpy(said, name, sizeof(said) - 1U);
}

static void ended(void *context, uint32_t code)
{
    (void) context;
    exits++;
    exit_code = code;
}

static void faulted(void *context, uint32_t vector)
{
    (void) context;
    (void) vector;
    faults++;
}

static const W16Os os = {.stub = say, .exit = ended, .fault = faulted};
static const CpuCallouts callouts = {NULL, NULL, NULL, NULL, w16_entry};

static uint16_t word_arg(GuestRegs *regs, uint32_t at)
{
    uint16_t value = 0;

    (void) cpu_read16(&vm, regs->ss, (regs->esp & 0xFFFFU) + at, &value);

    return value;
}

/* A Pascal entry of two words: their sum. */
static cpu_next_t add(W16Host *self, GuestRegs *regs)
{
    (void) self;
    regs->eax = (uint16_t) (word_arg(regs, 6) + word_arg(regs, 4));

    return CpuGoOn;
}

/* A cdecl entry: its first argument back; the caller drops it. */
static cpu_next_t first(W16Host *self, GuestRegs *regs)
{
    (void) self;
    regs->eax = word_arg(regs, 4);

    return CpuGoOn;
}

/* A register-based entry: BX and the carry set, and its own return. */
static cpu_next_t registers(W16Host *self, GuestRegs *regs)
{
    regs->ebx = 0x1234;
    regs->eflags |= 1U;

    return cpu_far_return(self->vm, regs, 0) ? CpuGoOn : CpuStop;
}

static const W16Built kernel[] = {
    {5, W16Pascal, 4, add, "LOCALALLOC"},
    {7, W16Cdecl, 0, first, "LOCALFREE"},
    {9, W16Register, 0, registers, "LOCALLOCK"},
};
static const W16Registry kernel_registry = {kernel, sizeof(kernel) / sizeof(kernel[0])};

/* A caller's stack: its words, then its far return to 0017:1234, SS:SP at the return. */
static void called(GuestRegs *regs, const uint16_t *words, uint32_t count)
{
    uint16_t stack = 0;
    uint32_t base = 0;

    vmhost_fake_start_protected(&vm, &fake, &segments, NULL, 0);
    memset(&global, 0, sizeof(global));
    memset(&host, 0, sizeof(host));
    w16_global_start(&global, &vm);
    host.vm = &vm;
    host.global = &global;
    host.os = &os;
    host.registries[W16ModuleKernel] = &kernel_registry;
    vm.callouts_context = &host;
    if (vm.backend->memory_reserve(&vm, 0x1000, &base) && cpu_selectors_alloc(&vm, 1, &stack)) {
        CpuDescriptor descriptor = cpu_descriptor(base, 0x0FFF, CpuSegmentData16);

        (void) cpu_segments_set(&vm, stack, 1, &descriptor);
    }
    memset(regs, 0, sizeof(*regs));
    regs->ss = stack;
    regs->esp = 0x0800;
    for (uint32_t at = 0; at < count; at++) {
        (void) cpu_push16(&vm, regs, words[at]);
    }
    (void) cpu_push16(&vm, regs, 0x0017);
    (void) cpu_push16(&vm, regs, 0x1234);
    says = 0;
    said[0] = '\0';
    exits = 0;
    exit_code = 0;
    faults = 0;
}

static void test_conventions(void)
{
    static const uint16_t pair[] = {30, 12};
    static const uint16_t one[] = {0x55};
    GuestRegs regs;

    called(&regs, pair, 2);
    host_expect("a Pascal entry",
                w16_entry(&vm, W16_ENTRY_INDEX(W16ModuleKernel, 5), &regs) == CpuGoOn);
    host_expect_u32("its answer", regs.eax, 42);
    host_expect_u32("back at its caller", regs.eip, 0x1234);
    host_expect_u32("in its CS", regs.cs, 0x0017);
    host_expect_u32("its arguments dropped", regs.esp, 0x0800);

    called(&regs, one, 1);
    host_expect("a cdecl entry",
                w16_entry(&vm, W16_ENTRY_INDEX(W16ModuleKernel, 7), &regs) == CpuGoOn);
    host_expect_u32("its answer", regs.eax, 0x55);
    host_expect_u32("its argument left for the caller", regs.esp, 0x07FE);

    called(&regs, NULL, 0);
    host_expect("a register-based entry",
                w16_entry(&vm, W16_ENTRY_INDEX(W16ModuleKernel, 9), &regs) == CpuGoOn);
    host_expect_u32("its registers", regs.ebx, 0x1234);
    host_expect_u32("its carry", regs.eflags & 1U, 1);
    host_expect_u32("its own return", regs.eip, 0x1234);
    host_expect("the task goes on", !host.ended);
}

/* An entry nobody built ends the task, naming itself, as an undefined dynalink did. */
static void test_unbuilt(void)
{
    GuestRegs regs;

    called(&regs, NULL, 0);
    host_expect("USER.174 stops",
                w16_entry(&vm, W16_ENTRY_INDEX(W16ModuleUser, 174), &regs) == CpuStop);
    host_expect_string("named", said, "USER!LOADICON");
    host_expect("the task ended", host.ended);
    host_expect_u32("with 104h", host.exit_code, W16_EXIT_UNBUILT);

    called(&regs, NULL, 0);
    host_expect("USER.999 stops",
                w16_entry(&vm, W16_ENTRY_INDEX(W16ModuleUser, 999), &regs) == CpuStop);
    host_expect_string("by its number", said, "USER!#999");

    called(&regs, NULL, 0);
    host_expect("a KERNEL entry not in its registry",
                w16_entry(&vm, W16_ENTRY_INDEX(W16ModuleKernel, 91), &regs) == CpuStop);
    host_expect_string("INITTASK", said, "KERNEL!INITTASK");
    host_expect_u32("said once each", says, 1);
}

/* A system entry's far address: its stub in its module's block. */
static void test_targets(void)
{
    uint16_t selector = 0;
    uint16_t offset = 0;
    GuestRegs regs;

    called(&regs, NULL, 0);
    host.entries[W16ModuleUser] =
        (CpuEntries) {0x002F, 8, 6, W16_ENTRY_INDEX(W16ModuleUser, 0), 1000};
    host_expect("USER.1", w16_system_target(&host, W16ModuleUser, 1, &selector, &offset));
    host_expect_u32("in USER's block", selector, 0x002F);
    host_expect_u32("its stub", offset, 8 + 6);
    host_expect("none past the block",
                !w16_system_target(&host, W16ModuleUser, 1000, &selector, &offset));
    host_expect("none in a module with no block",
                !w16_system_target(&host, W16ModuleGdi, 1, &selector, &offset));
}

/* @p regs at a fresh call: @p words pushed as a Pascal caller pushes them, then its return. */
static void push_call(GuestRegs *regs, const uint16_t *words, uint32_t count)
{
    regs->esp = 0x0800;
    for (uint32_t at = 0; at < count; at++) {
        (void) cpu_push16(&vm, regs, words[at]);
    }
    (void) cpu_push16(&vm, regs, 0x0017);
    (void) cpu_push16(&vm, regs, 0x1234);
}

/*
 * A Throw within the call its Catch ran in goes back to Catch's caller. One
 * from a call that began after Catch stops it, and goes back once the call
 * that Catch ran in is the newest again; none begins meanwhile.
 */
static void test_throw_levels(void)
{
    GuestRegs regs;
    uint16_t sp = 0;

    called(&regs, NULL, 0);

    const uint16_t catch_words[] = {regs.ss, 0x0100};
    const uint16_t throw_words[] = {regs.ss, 0x0100, 7};
    const W16Level outer = {NULL, regs.ss, 0x0900};
    const W16Level inner = {&outer, regs.ss, 0x0700};

    host.level = &outer;
    push_call(&regs, catch_words, 2);
    host_expect("Catch", k16_Catch(&host, &regs) == CpuGoOn);
    (void) cpu_read16(&vm, regs.ss, 0x0100 + 4, &sp);
    host_expect_u32("its stack 16 bytes below the caller's", sp, 0x0800 - 16);
    push_call(&regs, throw_words, 3);
    host_expect("a Throw in Catch's call", k16_Throw(&host, &regs) == CpuGoOn);
    host_expect_u32("goes back to Catch's caller", regs.eip, 0x1234);
    host_expect_u32("to its stack", regs.esp & 0xFFFFU, 0x0800);
    host_expect_u32("with the value thrown", regs.eax & 0xFFFFU, 7);

    host.level = &inner;
    push_call(&regs, throw_words, 3);
    host_expect("a Throw from a call within it stops that", k16_Throw(&host, &regs) == CpuStop);
    host_expect("and is on its way", host.thrown.on);
    host_expect("no call begins meanwhile",
                w16_call_far(&host, &regs, 0x000F, 0, NULL, 0) == CpuRunStopped);
    host.level = &outer;
    regs.eip = 0;
    host_expect("in Catch's call it goes back", w16_throw_on(&host, &regs) == CpuGoOn);
    host_expect_u32("to Catch's caller", regs.eip, 0x1234);
    host_expect_u32("with the value", regs.eax & 0xFFFFU, 7);
    host_expect("and is over", !host.thrown.on);
    host.level = NULL;
}

/* A call from 32-bit code whose 16-bit callee calls USER.174, which nobody built. */
static const VmhostFakeStep unbuilt_call[] = {
    {CpuStepEntry, {W16_ENTRY_INDEX(W16ModuleUser, 174), 0, 0}, 0x0010, NULL},
};

/*
 * A stop inside a call from 32-bit code ends the task there and then, since
 * the 32-bit frames between that call and the task's start cannot be
 * unwound; a call the levels have no room for ends it too, named.
 */
static void test_nested_stop(void)
{
    GuestRegs regs;

    called(&regs, NULL, 0);
    vm.callouts = &callouts;
    vm.return_cs = 0x001F;
    fake.steps = unbuilt_call;
    fake.count = 1;
    fake.taken = 0;
    host_expect("the call stops",
                w16_call_far(&host, &regs, 0x0017, 0x0100, NULL, 0) == CpuRunStopped);
    host_expect_string("at the unbuilt entry", said, "USER!LOADICON");
    host_expect_u32("the process ends there", exits, 1);
    host_expect_u32("with 104h", exit_code, W16_EXIT_UNBUILT);
    host_expect_u32("by no fault", faults, 0);
    host_expect("its end begun", host.finishing);

    called(&regs, NULL, 0);
    vm.callouts = &callouts;
    vm.return_cs = 0x001F;
    vm.depth = CPU_DEPTH_MAX;
    host_expect("a call past the levels is not made",
                w16_call_far(&host, &regs, 0x0017, 0x0100, NULL, 0) == CpuRunNotRun);
    host_expect_string("named", said, "W16HOST!NESTING");
    host_expect_u32("the process ends", exits, 1);
    host_expect_u32("with 105h", exit_code, W16_EXIT_NESTED);
}

void test_w16_entry(void)
{
    test_conventions();
    test_unbuilt();
    test_targets();
    test_nested_stop();
    test_throw_levels();
}
