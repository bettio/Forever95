/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include "cpu.h"
#include "vmhost_fake.h"

static VmhostFake fake;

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

static const CpuCallouts recorded = {on_interrupt, on_port, on_halt, on_fault};

/* Each event goes to its callout in turn, until one stops the run. */
static void test_run(void)
{
    static const VmhostFakeStep steps[] = {
        {CpuStepInterrupt, {0x21, 0, 0}, 0x0105}, {CpuStepPort, {13, 0, 0x80}, 0x0107},
        {CpuStepHalt, {0, 0, 0}, 0x0108},         {CpuStepFault, {14, 4, 0x100000}, 0x0109},
        {CpuStepInterrupt, {0x20, 0, 0}, 0x010B},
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

void test_vmhost_cpu(void)
{
    test_linear();
    test_copies();
    test_run();
}
