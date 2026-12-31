/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * DOSHOST's machine (machine.c) and BIOS (bios.c) on the fake backend: the
 * ROM and its vectors, a tick delivered into it at a step's deadline, its
 * host call raising the data area's count, its EOI through DOS's port
 * callout, a program's HLT waiting for the next tick, a sped-up timer's
 * share of a tick, one due with the interrupts off, midnight, INT 1Ah's
 * clock, INT 11h, 12h and 15h, a step for a sound card that plays, and an
 * error of the coprocessor's, from its interrupt to where the program goes on.
 */
#include "host_test.h"

#include <string.h>

#include "bios.h"
#include "bios_clock.h"
#include "dos.h"
#include "machine.h"
#include "vmhost_fake.h"

#define START 5000U
#define PSP 0x1000U

static VmhostFake fake;
static Vm vm;
static Dos dos;
static Machine machine;
static uint32_t clock_time;
static uint32_t waited_until;
/* The milliseconds that a wait ends early by, as the kernel's do that count by tens. */
static uint32_t early;

static uint32_t fake_now(void *context)
{
    (void) context;

    return clock_time;
}

static void fake_wait(void *context, uint32_t until)
{
    (void) context;
    waited_until = until;
    clock_time = until - early;
}

/* The timer's counts for the same time. */
static uint32_t fake_counts(void *context)
{
    (void) context;

    return (uint32_t) ((uint64_t) clock_time * 1193182U / 1000U);
}

static bool fake_write(void *context, uint16_t handle, const uint8_t *bytes, uint32_t count,
                       uint32_t *written_out)
{
    (void) context;
    (void) handle;
    (void) bytes;
    *written_out = count;

    return true;
}

static void fake_stub(void *context, const char *name)
{
    (void) context;
    (void) name;
}

static bool port_in(void *context, uint16_t port, uint8_t *value_out)
{
    (void) context;

    return machine_port_in(&machine, port, value_out);
}

static bool port_out(void *context, uint16_t port, uint8_t value)
{
    (void) context;

    return machine_port_out(&machine, port, value);
}

static const DosOs os = {
    .write = fake_write,
    .stub = fake_stub,
    .port_in = port_in,
    .port_out = port_out,
};

static const MachineClock clock = {.now = fake_now, .wait = fake_wait, .counts = fake_counts};

/* A sound card's way out, which is short of 22 frames for each millisecond that has gone by. */
static uint32_t heard;

static bool ears_present(void *context)
{
    (void) context;

    return true;
}

static bool ears_open(void *context)
{
    (void) context;
    heard = 0;

    return true;
}

static int32_t ears_due(void *context)
{
    (void) context;

    return (int32_t) ((clock_time - START) * 22U - heard);
}

static void ears_play(void *context, const int16_t *frames, uint32_t count)
{
    (void) context;
    (void) frames;
    heard += count;
}

static void ears_close(void *context)
{
    (void) context;
}

static const SoundBlasterHost ears = {ears_present, ears_open, ears_due, ears_play, ears_close};

static uint32_t ticks(void)
{
    uint32_t at = 0x46C;

    return (uint32_t) fake.memory[at] | ((uint32_t) fake.memory[at + 1] << 8) |
           ((uint32_t) fake.memory[at + 2] << 16) | ((uint32_t) fake.memory[at + 3] << 24);
}

static uint16_t word_at(uint32_t linear)
{
    return (uint16_t) (fake.memory[linear] | (fake.memory[linear + 1] << 8));
}

static void start(const VmhostFakeStep *steps, uint32_t count, GuestRegs *regs)
{
    vmhost_fake_start(&vm, &fake, steps, count);
    memset(regs, 0, sizeof(*regs));
    regs->cs = PSP;
    regs->ss = PSP;
    regs->esp = 0xFFFE;
    regs->eip = 0x0100;
    regs->eflags = CPU_FLAG_INTERRUPT;
    clock_time = START;
    waited_until = 0;
    early = 0;
    /* INT 6's vector DOS's own stub, as the loader lays it: the fault that ends each run. */
    fake.memory[0x06 * 4] = 0x0C;
    fake.memory[0x06 * 4 + 2] = 0x00;
    fake.memory[0x06 * 4 + 3] = 0xF0;
    dos_start(&vm, &dos, &os, NULL, PSP);
    host_expect("the BIOS laid", bios_start(&vm));
    host_expect("the machine started", machine_start(&machine, &vm, regs, &clock, 1000));
}

/* The tick's frame is popped as the ROM's IRET would, so the program goes on. */
static void ended(Vm *machine_vm, GuestRegs *regs)
{
    (void) machine_vm;
    regs->cs = PSP;
    regs->eip = 0x0120;
    regs->esp = 0xFFFE;
    regs->eflags = CPU_FLAG_INTERRUPT;
}

static void at_tick(Vm *machine_vm, GuestRegs *regs)
{
    (void) machine_vm;
    (void) regs;
    clock_time = START + 55;
}

/* The ROM's mov al, 20h, which the fake backend does not run. */
static void eoi_in_al(Vm *machine_vm, GuestRegs *regs)
{
    (void) machine_vm;
    regs->eax = 0x20;
}

static void test_tick(void)
{
    static const VmhostFakeStep steps[] = {
        {CpuStepStopped, {CPU_STOPPED_DEADLINE, 0, 0}, 0x0110, at_tick},
        {CpuStepHalt, {0, 0, 0}, 0x0202, NULL},
        {CpuStepPort, {13, 0, 0x20}, 0x0207, eoi_in_al},
        {CpuStepFault, {6, 0, 0}, 0x0300, ended},
    };
    GuestRegs regs;

    start(steps, sizeof(steps) / sizeof(steps[0]), &regs);
    host_expect_u32("INT 08h into the ROM", word_at(0x08 * 4), MACHINE_ROM_START);
    host_expect_u32("its segment", word_at(0x08 * 4 + 2), MACHINE_ROM_SEGMENT);
    host_expect_u32("INT 1Ch an IRET of the ROM's", word_at(0x1C * 4), 0x020B);
    host_expect_u32("the ROM's first byte, push ax", fake.memory[0xF0200], 0x50);
    host_expect_u32("the start's count", ticks(), 1000);
    host_expect("timed", vm.timed);
    host_expect_u32("the first deadline, the next tick", vm.until, START + 55);

    host_expect("ended by the fault", cpu_run(&vm, &regs));
    host_expect_u32("a tick raised the count", ticks(), 1001);
    uint8_t isr = 0;

    host_expect("OCW3", machine_port_out(&machine, 0x20, 0x0B));
    host_expect("read", machine_port_in(&machine, 0x20, &isr));
    host_expect_u32("the ROM's OUT ended it", isr, 0);
}

static void test_idle(void)
{
    static const VmhostFakeStep steps[] = {
        {CpuStepHalt, {0, 0, 0}, 0x0101, NULL},
        {CpuStepFault, {6, 0, 0}, 0x0300, NULL},
    };
    GuestRegs regs;

    start(steps, sizeof(steps) / sizeof(steps[0]), &regs);
    host_expect("ended by the fault", cpu_run(&vm, &regs));
    host_expect_u32("the HLT waited for the next tick", waited_until, START + 55);
}

/* An interrupt alone ends a halt: with none due after the wait, the guest halts again. */
static void test_halt_again(void)
{
    static DosMouse mouse;
    GuestRegs regs;

    start(NULL, 0, &regs);
    early = 3;
    regs.eip = 0x0101;
    host_expect("a wait too short", machine_callouts.halt(&vm, &regs) == CpuGoOn);
    host_expect_u32("back at the HLT", regs.eip, 0x0100);
    host_expect_u32("no interrupt", regs.esp, 0xFFFE);
    host_expect_u32("the next one is for the rest", vm.until, START + 55);
    early = 0;
    regs.eip = 0x0101;
    host_expect("a wait to the tick", machine_callouts.halt(&vm, &regs) == CpuGoOn);
    host_expect_u32("its handler", regs.eip, MACHINE_ROM_START);
    host_expect_u32("goes back past the HLT", word_at(PSP * 16U + 0xFFFEU - 6U), 0x0101);

    start(NULL, 0, &regs);
    host_expect("a key", machine_key(&machine, 0x1E, false, true));
    regs.eip = 0x0101;
    host_expect("halted with it due", machine_callouts.halt(&vm, &regs) == CpuGoOn);
    host_expect_u32("no wait", waited_until, 0);
    host_expect_u32("goes back past the HLT", word_at(PSP * 16U + 0xFFFEU - 6U), 0x0101);

    /* The mouse's handler is called as an interrupt's is. */
    start(NULL, 0, &regs);
    memset(&mouse, 0, sizeof(mouse));
    mouse.mask = 1;
    mouse.pending = 1;
    machine.mouse = &mouse;
    early = 3;
    regs.eip = 0x0101;
    host_expect("halted with the mouse moved", machine_callouts.halt(&vm, &regs) == CpuGoOn);
    host_expect("its handler called", mouse.in_call);
    host_expect_u32("goes back past the HLT", word_at(PSP * 16U + 0xFFFEU - 6U), 0x0101);

    /* What is not a HLT goes on where it was. */
    start(NULL, 0, &regs);
    host_expect("a step's end", machine_callouts.stopped(&vm, 0, &regs) == CpuGoOn);
    host_expect_u32("no step back", regs.eip, 0x0100);
}

static void after_10(Vm *machine_vm, GuestRegs *regs)
{
    (void) machine_vm;
    (void) regs;
    clock_time += 10;
}

/*
 * A tick that fell due with the guest's interrupts off comes when the program
 * looks at the timer, not as they go on (ADR-372): 5966 counts are 5 ms.
 */
static void test_tick_kept(void)
{
    GuestRegs regs;

    start(NULL, 0, &regs);
    host_expect("the timer's mode", machine_port_out(&machine, 0x43, 0x34));
    host_expect("its divisor's low byte", machine_port_out(&machine, 0x40, 5966 & 0xFF));
    host_expect("its high one", machine_port_out(&machine, 0x40, 5966 >> 8));
    regs.eflags = 0;
    host_expect("off", machine_callouts.stopped(&vm, CPU_STOPPED_DEADLINE, &regs) == CpuGoOn);
    clock_time += 6;
    regs.eflags = CPU_FLAG_INTERRUPT;
    host_expect("on again", machine_callouts.stopped(&vm, CPU_STOPPED_DEADLINE, &regs) == CpuGoOn);
    host_expect_u32("the program goes on", regs.eip, 0x0100);
    host_expect_u32("for the shortest run", vm.until, clock_time + 1);
    host_expect("the timer's count asked for", machine_port_out(&machine, 0x43, 0x00));
    host_expect("a port", machine_callouts.stopped(&vm, CPU_STOPPED_DEADLINE, &regs) == CpuGoOn);
    host_expect_u32("the tick's handler", regs.eip, MACHINE_ROM_START);

    /* The next has the interrupts on since the event before. */
    host_expect("ended", machine_port_out(&machine, 0x20, 0x20));
    regs.cs = PSP;
    regs.eip = 0x0100;
    regs.eflags = CPU_FLAG_INTERRUPT;
    host_expect("on", machine_callouts.stopped(&vm, CPU_STOPPED_DEADLINE, &regs) == CpuGoOn);
    host_expect_u32("none due", regs.eip, 0x0100);
    clock_time += 5;
    host_expect("due", machine_callouts.stopped(&vm, CPU_STOPPED_DEADLINE, &regs) == CpuGoOn);
    host_expect_u32("its handler at once", regs.eip, MACHINE_ROM_START);
}

/* While the card plays the guest has a step every 10 ms, and is told of the block's end in one. */
static void test_sound(void)
{
    static const VmhostFakeStep steps[] = {
        {CpuStepStopped, {CPU_STOPPED_DEADLINE, 0, 0}, 0x0110, after_10},
        {CpuStepHalt, {0, 0, 0}, 0x0111, NULL},
        {CpuStepFault, {6, 0, 0}, 0x0300, NULL},
    };
    static SoundBlaster card;
    static Dma dma;
    GuestRegs regs;

    start(steps, sizeof(steps) / sizeof(steps[0]), &regs);
    dma_start(&dma);
    soundblaster_start(&card, &ears, NULL, &machine.pc, &dma, &vm);
    machine.sound = &card;
    host_expect("the card's interrupt let through", machine_port_out(&machine, 0x21, 0x98));
    /* 80h: 15 ms and a little of silence, at the 22050 a second that a reset leaves. */
    host_expect("a command", soundblaster_port_out(&card, 0x22C, 0x80) &&
                                 soundblaster_port_out(&card, 0x22C, 0x4F) &&
                                 soundblaster_port_out(&card, 0x22C, 0x01));
    host_expect("ended by the fault", cpu_run(&vm, &regs));
    host_expect_u32("the block, in two steps, and nothing after it yet", heard, 0x150);
    host_expect_u32("the HLT waited for the next", waited_until, START + 20);
    host_expect_u32("and the block's end went to its handler", regs.esp, 0xFFFE - 6U);
    host_expect("which is interrupt 5's", pc_serving(&machine.pc, 5));
    host_expect("nothing plays on", !soundblaster_busy(&card));

    /* A card at rest changes nothing: the next tick's is the deadline. */
    start(steps, 0, &regs);
    soundblaster_start(&card, &ears, NULL, &machine.pc, &dma, &vm);
    machine.sound = &card;
    clock_time = START + 5;
    host_expect("a wait", machine_callouts.halt(&vm, &regs) == CpuGoOn);
    host_expect_u32("to the tick", waited_until, START + 55);
}

/* An interrupt of the timer's taken and ended, and the BIOS's handler's call to its host. */
static void tick_through_bios(GuestRegs *regs)
{
    pc_raise(&machine.pc, PC_IRQ_TIMER);
    pc_acknowledge(&machine.pc);
    host_expect("its EOI", machine_port_out(&machine, 0x20, 0x20));
    regs->cs = MACHINE_ROM_SEGMENT;
    regs->eip = 0x0202;
    host_expect("the host call", machine_callouts.halt(&vm, regs) == CpuGoOn);
}

static void test_share_and_midnight(void)
{
    GuestRegs regs;

    start(NULL, 0, &regs);
    host_expect("mode", machine_port_out(&machine, 0x43, 0x36));
    host_expect("low", machine_port_out(&machine, 0x40, 0x00));
    host_expect("high", machine_port_out(&machine, 0x40, 0x40));
    for (uint32_t call = 0; call < 3; call++) {
        tick_through_bios(&regs);
    }
    host_expect_u32("three quarters: no tick yet", ticks(), 1000);
    tick_through_bios(&regs);
    host_expect_u32("the fourth makes one", ticks(), 1001);

    fake.memory[0x46C] = 0xAF;
    fake.memory[0x46D] = 0x00;
    fake.memory[0x46E] = 0x18;
    fake.memory[0x46F] = 0x00;
    for (uint32_t call = 0; call < 4; call++) {
        tick_through_bios(&regs);
    }
    host_expect_u32("past midnight, 0", ticks(), 0);
    host_expect_u32("and 40:70 set", fake.memory[0x470], 1);
    host_expect_u32("a day went past", machine_day_passed(&vm), 1);
    host_expect_u32("which is told once", machine_day_passed(&vm), 0);
}

/* A count that is set is told at once, and the data area goes on from it at its next tick. */
static void test_count_set(void)
{
    GuestRegs regs;

    start(NULL, 0, &regs);
    host_expect_u32("the count is the data area's", machine_count(&machine, &vm), 1000);
    machine_set_count(&machine, 0x00081234);
    host_expect_u32("a new one is told at once", machine_count(&machine, &vm), 0x00081234);
    host_expect_u32("and not there yet", ticks(), 1000);
    tick_through_bios(&regs);
    host_expect_u32("the next tick goes on from it", ticks(), 0x00081235);
    host_expect_u32("the two are one again", machine_count(&machine, &vm), 0x00081235);
    tick_through_bios(&regs);
    host_expect_u32("and stay so", ticks(), 0x00081236);
    host_expect_u32("told as well", machine_count(&machine, &vm), 0x00081236);
}

/* The PC's time as the clock's own system tells it, and as it was set. */
static DosTime told_time;
static uint32_t told_sets;

static void told_local_time(void *context, DosTime *time_out)
{
    (void) context;
    *time_out = told_time;
}

static uint32_t told_count(void *context)
{
    (void) context;

    return 0x00123456;
}

static bool told_time_set(void *context, const DosTime *time)
{
    (void) context;
    told_time = *time;
    told_sets++;

    return true;
}

static uint32_t milliseconds_of(const DosTime *time)
{
    return ((time->hour * 60U + time->minute) * 60U + time->second) * 1000U +
           time->hundredths * 10U;
}

/* INT 1Ah by DOS's time: the count both ways, the chip's date and time in BCD. */
static void test_clock(void)
{
    static const uint32_t counts[] = {0, 1, 18, 65535, 65536, 786520, 1573036};
    static const DosOs os = {.local_time = told_local_time, .time_set = told_time_set};
    static const DosOs counting = {.local_time = told_local_time, .tick_count = told_count};
    GuestRegs regs = {0};

    for (uint32_t at = 0; at < sizeof(counts) / sizeof(counts[0]); at++) {
        DosTime time = {0};

        bios_time_of(counts[at], &time);
        host_expect_u32("a count's time has that count", bios_ticks_of(milliseconds_of(&time)),
                        counts[at]);
    }
    told_time = (DosTime) {.year = 2026, .month = 12, .day = 10, .hour = 12};
    regs.eax = 0x000000AA;
    host_expect("1Ah 00h", bios_clock_call(&os, NULL, &regs));
    host_expect_u32("AL 0", regs.eax, 0);
    host_expect_u32("noon", (regs.ecx & 0xFFFF) << 16 | (regs.edx & 0xFFFF), 786518);
    regs.eax = 0x000000AA;
    host_expect("1Ah 00h of a host with a count", bios_clock_call(&counting, NULL, &regs));
    host_expect_u32("AL 0 there too", regs.eax, 0);
    host_expect_u32("its count", (regs.ecx & 0xFFFF) << 16 | (regs.edx & 0xFFFF), 0x00123456);

    regs.eax = 0x0100;
    regs.ecx = 0x0008;
    regs.edx = 0x1234;
    host_expect("1Ah 01h", bios_clock_call(&os, NULL, &regs));
    host_expect_u32("sets the PC's time", told_sets, 1);
    host_expect_u32("to the count's", bios_ticks_of(milliseconds_of(&told_time)), 0x00081234);
    host_expect_u32("and not the date",
                    told_time.year * 10000U + told_time.month * 100U + told_time.day, 20261210);

    told_time =
        (DosTime) {.year = 2026, .month = 12, .day = 10, .hour = 8, .minute = 1, .second = 33};
    regs.eflags = CPU_FLAG_CARRY;
    regs.eax = 0x0200;
    host_expect("1Ah 02h", bios_clock_call(&os, NULL, &regs));
    host_expect_u32("hours and minutes in BCD", regs.ecx & 0xFFFF, 0x0801);
    host_expect_u32("seconds", regs.edx & 0xFFFF, 0x3300);
    host_expect_u32("AH 0", regs.eax & 0xFFFF, 0);
    host_expect_u32("CF clear", regs.eflags & CPU_FLAG_CARRY, 0);
    regs.eax = 0x0400;
    host_expect("1Ah 04h", bios_clock_call(&os, NULL, &regs));
    host_expect_u32("the century and year", regs.ecx & 0xFFFF, 0x2026);
    host_expect_u32("the month and day", regs.edx & 0xFFFF, 0x1210);
    regs.eax = 0x0300;
    host_expect("1Ah 03h", bios_clock_call(&os, NULL, &regs));
    host_expect_u32("the chip alone", told_sets, 1);
    regs.eax = 0x0A00;
    host_expect("1Ah 0Ah not built", !bios_clock_call(&os, NULL, &regs));
}

static void test_bios(void)
{
    GuestRegs regs;
    uint8_t value = 0;

    start(NULL, 0, &regs);
    host_expect_u32("the equipment word", word_at(0x410), 0xC227);
    host_expect_u32("the keyboard buffer's end", word_at(0x482), 0x003E);
    host_expect_u32("the model", fake.memory[0xFFFFE], 0xFC);
    host_expect_u32("the video ROM's signature", word_at(0xC0000), 0xAA55);

    memset(&regs, 0, sizeof(regs));
    host_expect("11h", bios_call(&vm, 0x11, &regs));
    host_expect_u32("11h's AX", regs.eax & 0xFFFF, 0xC227);
    host_expect("12h", bios_call(&vm, 0x12, &regs));
    host_expect_u32("12h's AX", regs.eax & 0xFFFF, 0x0280);
    regs.eax = 0xC000;
    regs.eflags = CPU_FLAG_CARRY;
    host_expect("15h C0h", bios_call(&vm, 0x15, &regs));
    host_expect_u32("the table's segment", regs.es, 0xF000);
    host_expect_u32("and offset", regs.ebx & 0xFFFF, 0xE6F5);
    host_expect_u32("CF clear", regs.eflags & CPU_FLAG_CARRY, 0);
    host_expect_u32("its feature byte", fake.memory[0xFE6F5 + 5], 0x74);
    regs.eax = 0x4F1E;
    host_expect("15h 4Fh", bios_call(&vm, 0x15, &regs));
    host_expect_u32("the byte is the BIOS's", regs.eflags & CPU_FLAG_CARRY, CPU_FLAG_CARRY);
    regs.eax = 0x8600;
    regs.eflags = 0;
    host_expect("15h 86h", bios_call(&vm, 0x15, &regs));
    host_expect_u32("unsupported", (regs.eax >> 8) & 0xFF, 0x86);
    host_expect("not the BIOS's", !bios_call(&vm, 0x10, &regs));
    regs.eax = 0xABCD0801U;
    regs.ecx = 0x3333;
    regs.edx = 0x4480;
    regs.eflags = 0;
    host_expect("13h 08h of a hard disk", bios_call(&vm, 0x13, &regs));
    host_expect_u32("none there", regs.eax, 0xABCD0700U);
    host_expect("no size either", regs.ecx == 0 && regs.edx == 0);
    host_expect_u32("an error", regs.eflags & CPU_FLAG_CARRY, CPU_FLAG_CARRY);
    regs.eax = 0x0800;
    host_expect("not of a diskette", !bios_call(&vm, 0x13, &regs));
    regs.eax = 0x0201;
    regs.edx = 0x0080;
    host_expect("and no sector to read", !bios_call(&vm, 0x13, &regs));

    host_expect("61h", machine_port_in(&machine, 0x61, &value));
    host_expect_u32("as Windows 95's", value, 0x20);
    host_expect("64h", machine_port_in(&machine, 0x64, &value));
    host_expect_u32("the controller empty", value, 0x14);
    host_expect("80h written", machine_port_out(&machine, 0x80, 0x55));
    host_expect("the coprocessor's F0h written", machine_port_out(&machine, 0xF0, 0));
    host_expect("and F1h", machine_port_out(&machine, 0xF1, 0));
    host_expect("not F2h", !machine_port_out(&machine, 0xF2, 0));
    host_expect("not a port of the machine's", !machine_port_in(&machine, 0x3F8, &value));
}

/* Where the run was when it reached the stub's HLT, as the machine left it. */
static GuestRegs at_stub_regs;
static bool at_stub_reached;

static void at_stub(Vm *machine_vm, GuestRegs *regs)
{
    (void) machine_vm;
    at_stub_regs = *regs;
    at_stub_reached = true;
}

/* ADR-307: a divide error through the vector table, IP at the instruction, as a 386 takes it. */
static void test_divide(void)
{
    static const VmhostFakeStep steps[] = {
        {CpuStepFault, {0, 0, 0}, 0x0104, NULL},
        {CpuStepHalt, {0, 0, 0}, 0x0001, at_stub},
    };
    GuestRegs regs;
    uint32_t frame;

    at_stub_reached = false;
    start(steps, sizeof(steps) / sizeof(steps[0]), &regs);
    fake.memory[0x00] = 0x00;
    fake.memory[0x01] = 0x00;
    fake.memory[0x02] = 0x00;
    fake.memory[0x03] = 0xF0;
    host_expect("ended", cpu_run(&vm, &regs));
    host_expect("DOS's stub entered", at_stub_reached);
    host_expect_u32("vector 0's stub", at_stub_regs.cs, 0xF000);
    host_expect_u32("at its start", at_stub_regs.eip, 0);
    host_expect("interrupts off", (at_stub_regs.eflags & CPU_FLAG_INTERRUPT) == 0);
    frame = PSP * 16U + (at_stub_regs.esp & 0xFFFFU);
    host_expect_u32("IP at the instruction", word_at(frame), 0x0104);
    host_expect_u32("the program's CS", word_at(frame + 2U), PSP);
    host_expect_u32("its flags", word_at(frame + 4U) & CPU_FLAG_INTERRUPT, CPU_FLAG_INTERRUPT);
    host_expect("DOS's own INT 0 ended it", dos.faulted && dos.fault_vector == 0);
}

/* ADR-336: MOV EAX, CR0 does nothing in real mode, IP goes past it; LGDT ends the program. */
static void test_control(void)
{
    static const VmhostFakeStep steps[] = {
        {CpuStepFault, {13, 0, 0}, 0xFFFD, NULL},
        {CpuStepFault, {13, 0, 0}, 0x0107, at_stub},
    };
    static const VmhostFakeStep other[] = {{CpuStepFault, {6, 0, 0}, 0x0107, NULL}};
    static const uint8_t mov[] = {0x0F, 0x20, 0xC0};
    static const uint8_t lgdt[] = {0x0F, 0x01, 0x17};
    GuestRegs regs;

    at_stub_reached = false;
    start(steps, sizeof(steps) / sizeof(steps[0]), &regs);
    memcpy(&fake.memory[PSP * 16U + 0xFFFDU], mov, sizeof(mov));
    memcpy(&fake.memory[PSP * 16U + 0x0107U], lgdt, sizeof(lgdt));
    regs.eax = 0x12345678U;
    host_expect("ended", cpu_run(&vm, &regs));
    host_expect("the run went on", at_stub_reached);
    host_expect_u32("past the MOV, IP a word", at_stub_regs.eip, 0);
    host_expect_u32("EAX as it was", at_stub_regs.eax, 0x12345678U);
    host_expect("LGDT is the program's fault", dos.faulted && dos.fault_vector == 13);

    start(other, sizeof(other) / sizeof(other[0]), &regs);
    memcpy(&fake.memory[PSP * 16U + 0x0107U], mov, sizeof(mov));
    host_expect("ended", cpu_run(&vm, &regs));
    host_expect("no other fault at one is passed over", dos.faulted && dos.fault_vector == 6);
}

/* Division by zero, not masked, with the summary and the busy bit; and the same one cleared. */
#define DIVIDED_BY_ZERO 0xB884U
#define CLEARED 0x3800U
/* The coprocessor's routine in the ROM, and past its HLT; INT 75h's own. */
#define ROM_ERROR 0x024FU
#define ROM_ERROR_RETURNED 0x0252U
#define ROM_INT_75 0x0254U
#define FWAIT 0x9BU
#define ANOTHER 0xD9U

/* The program at PSP:0100, FWAIT and then an instruction of the coprocessor's, with an error. */
static void start_with_error(GuestRegs *regs)
{
    start(NULL, 0, regs);
    fake.memory[PSP * 16U + 0x0100U] = FWAIT;
    fake.memory[PSP * 16U + 0x0101U] = ANOTHER;
    vmhost_fake_coprocessor(&vm, DIVIDED_BY_ZERO);
}

static bool error_faults(GuestRegs *regs)
{
    static const CpuEvent event = {16, 0, 0};

    return machine_callouts.fault(&vm, &event, regs) == CpuGoOn;
}

/* The two controllers' interrupts in service: the slave's in the high byte. */
static uint32_t in_service(void)
{
    uint8_t master = 0;
    uint8_t slave = 0;

    host_expect("the master asked",
                machine_port_out(&machine, 0x20, 0x0B) && machine_port_in(&machine, 0x20, &master));
    host_expect("the slave asked",
                machine_port_out(&machine, 0xA0, 0x0B) && machine_port_in(&machine, 0xA0, &slave));

    return (uint32_t) master | ((uint32_t) slave << 8);
}

/* A handler's EOI to both, and its IRET to the ROM's routine, which runs on to its HLT. */
static void handler_returns(GuestRegs *regs)
{
    host_expect("the slave's EOI", machine_port_out(&machine, 0xA0, 0x20));
    host_expect("the master's", machine_port_out(&machine, 0x20, 0x20));
    regs->cs = MACHINE_ROM_SEGMENT;
    regs->eip = ROM_ERROR_RETURNED;
    regs->eflags = 0;
    regs->esp = 0xFFFE - 6U;
    host_expect("the ROM's call", machine_callouts.halt(&vm, regs) == CpuGoOn);
    host_expect_u32("its IRET next", regs->eip, ROM_ERROR_RETURNED + 1U);
    regs->cs = PSP;
    regs->eip = word_at(PSP * 16U + 0xFFFEU - 6U);
    regs->eflags = CPU_FLAG_INTERRUPT;
    regs->esp = 0xFFFE;
}

static void test_error_told(void)
{
    GuestRegs regs;

    start_with_error(&regs);
    host_expect_u32("INT 75h the ROM's", word_at(0x75 * 4), ROM_INT_75);
    host_expect_u32("its segment", word_at(0x75 * 4 + 2), MACHINE_ROM_SEGMENT);
    host_expect("an error", error_faults(&regs));
    host_expect_u32("its interrupt, through the ROM", regs.eip, ROM_ERROR);
    host_expect_u32("in the ROM's segment", regs.cs, MACHINE_ROM_SEGMENT);
    host_expect("with the interrupts off", (regs.eflags & CPU_FLAG_INTERRUPT) == 0);
    host_expect_u32("back to the FWAIT", word_at(PSP * 16U + 0xFFFEU - 6U), 0x0100);
    host_expect_u32("in service", in_service(), 0x2004);
    host_expect_u32("the error there for its handler", fake.coprocessor, DIVIDED_BY_ZERO);

    /* A handler that waits for the coprocessor before it has cleared the error goes on. */
    regs.cs = PSP;
    regs.eip = 0x0100;
    regs.esp = 0xFFFE - 12U;
    host_expect("in the handler", error_faults(&regs));
    host_expect_u32("past the FWAIT", regs.eip, 0x0101);
    host_expect_u32("the error still there", fake.coprocessor, DIVIDED_BY_ZERO);

    /* It leaves the error: the program goes on past the FWAIT, and can read it. */
    handler_returns(&regs);
    host_expect("the same error", error_faults(&regs));
    host_expect_u32("no interrupt: past the FWAIT", regs.eip, 0x0101);
    host_expect_u32("in the program", regs.cs, PSP);
    host_expect_u32("the error still there", fake.coprocessor, DIVIDED_BY_ZERO);
    host_expect_u32("nothing in service", in_service(), 0);

    /* What waits next asks again, and goes on without it. */
    host_expect("at another instruction", error_faults(&regs));
    host_expect_u32("the interrupt", regs.eip, ROM_ERROR);
    handler_returns(&regs);
    host_expect("the same error", error_faults(&regs));
    host_expect_u32("at the instruction still", regs.eip, 0x0101);
    host_expect_u32("the error cleared for it", fake.coprocessor, CLEARED);
}

static void test_error_cleared(void)
{
    GuestRegs regs;

    /* The handler clears it, and the next error is told as the first was. */
    start_with_error(&regs);
    host_expect("an error", error_faults(&regs));
    fake.coprocessor = CLEARED;
    handler_returns(&regs);
    fake.coprocessor = DIVIDED_BY_ZERO;
    host_expect("another", error_faults(&regs));
    host_expect_u32("its interrupt", regs.eip, ROM_ERROR);

    /* It clears it and leaves by a jump, back on the program's stack: another is told. */
    start_with_error(&regs);
    host_expect("an error", error_faults(&regs));
    host_expect("ended",
                machine_port_out(&machine, 0xA0, 0x20) && machine_port_out(&machine, 0x20, 0x20));
    regs.cs = PSP;
    regs.eip = 0x0100;
    regs.esp = 0xFFFE;
    regs.eflags = CPU_FLAG_INTERRUPT;
    host_expect("another", error_faults(&regs));
    host_expect_u32("its interrupt", regs.eip, ROM_ERROR);

    /* From a deeper stack too, once an event has seen that the first is gone. */
    start_with_error(&regs);
    host_expect("an error", error_faults(&regs));
    host_expect("ended",
                machine_port_out(&machine, 0xA0, 0x20) && machine_port_out(&machine, 0x20, 0x20));
    regs.cs = PSP;
    regs.eip = 0x0100;
    regs.esp = 0xFF00;
    regs.eflags = CPU_FLAG_INTERRUPT;
    fake.coprocessor = CLEARED;
    host_expect("an event", machine_callouts.stopped(&vm, 0, &regs) == CpuGoOn);
    fake.coprocessor = DIVIDED_BY_ZERO;
    host_expect("another", error_faults(&regs));
    host_expect_u32("its interrupt", regs.eip, ROM_ERROR);
}

/* With the interrupts off, or this one shut out, the program goes on, and has it later. */
static void test_error_waits(void)
{
    GuestRegs regs;

    start_with_error(&regs);
    regs.eflags = 0;
    host_expect("an error", error_faults(&regs));
    host_expect_u32("past the FWAIT", regs.eip, 0x0101);
    host_expect_u32("the error still there", fake.coprocessor, DIVIDED_BY_ZERO);
    host_expect("a step until they are on", (regs.eflags & CPU_FLAG_WINDOW) != 0);
    regs.eflags = CPU_FLAG_INTERRUPT;
    host_expect("on", machine_callouts.stopped(&vm, 0, &regs) == CpuGoOn);
    host_expect_u32("the interrupt", regs.eip, ROM_ERROR);
    host_expect_u32("back to where it was", word_at(PSP * 16U + 0xFFFEU - 6U), 0x0101);

    start_with_error(&regs);
    host_expect("shut out", machine_port_out(&machine, 0xA1, 0xAE));
    host_expect("an error", error_faults(&regs));
    host_expect_u32("past the FWAIT", regs.eip, 0x0101);
    host_expect("let in", machine_port_out(&machine, 0xA1, 0x8E));
    host_expect("an event", machine_callouts.stopped(&vm, 0, &regs) == CpuGoOn);
    host_expect_u32("the interrupt", regs.eip, ROM_ERROR);

    /* A tick that is due comes first, and then the error's own. */
    start_with_error(&regs);
    pc_raise(&machine.pc, PC_IRQ_TIMER);
    host_expect("an error", error_faults(&regs));
    host_expect_u32("the tick's handler", regs.eip, MACHINE_ROM_START);
    host_expect("ended", machine_port_out(&machine, 0x20, 0x20));
    regs.cs = PSP;
    regs.eip = 0x0100;
    regs.esp = 0xFFFE;
    regs.eflags = CPU_FLAG_INTERRUPT;
    host_expect("the error again", error_faults(&regs));
    host_expect_u32("its interrupt", regs.eip, ROM_ERROR);
}

void test_vmhost_machine(void)
{
    test_tick();
    test_idle();
    test_halt_again();
    test_tick_kept();
    test_sound();
    test_share_and_midnight();
    test_count_set();
    test_clock();
    test_bios();
    test_divide();
    test_control();
    test_error_told();
    test_error_cleared();
    test_error_waits();
}
