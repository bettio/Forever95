/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * DOSHOST's PC (pc.c): the controllers' priority, masks, EOI, OCW3 and
 * initialization, the slave through the cascade, delivery as a processor
 * delivers, the timer's period, its backlog, reprogramming and counts, a
 * fast timer's ticks one after another and the BIOS's made of them, those
 * kept back while the guest's interrupts are off, an interrupt nobody has a
 * handler for, and the deadline a run is given.
 */
#include "host_test.h"

#include <string.h>

#include "pc.h"
#include "vmhost_fake.h"

/* The timer's counts go round, and here they do within the first tick. */
#define START 0xFFFFF000U
#define COUNTS_A_SECOND 1193182U
#define TICK_MS 55U
#define FULL_COUNT 65536U

static VmhostFake fake;
static Pc pc;

/* The time in the timer's counts, so many milliseconds from the start. */
static uint32_t at(uint32_t milliseconds)
{
    return START + (uint32_t) ((uint64_t) milliseconds * COUNTS_A_SECOND / 1000U);
}

static uint8_t pending_vector(void)
{
    uint8_t vector = 0;

    return pc_pending(&pc, &vector) ? vector : 0;
}

static uint8_t in(uint16_t port)
{
    uint8_t value = 0;

    host_expect("a port of the PC's", pc_port_in(&pc, port, at(0), &value));

    return value;
}

static void out(uint16_t port, uint8_t value)
{
    host_expect("a port of the PC's", pc_port_out(&pc, port, value, at(0)));
}

static void test_start(void)
{
    pc_start(&pc, at(0));
    host_expect_u32("the master's mask, as Windows 95's", in(0x21), 0xB8);
    host_expect_u32("the slave's", in(0xA1), 0x8E);
    host_expect_u32("nothing requested", in(0x20), 0);
    host_expect("nothing pending", pending_vector() == 0);
    host_expect("not a port of the PC's", !pc_port_out(&pc, 0x61, 0, at(0)));
}

static void test_priority(void)
{
    pc_start(&pc, at(0));
    out(0x21, 0x00);
    pc_raise(&pc, 3);
    pc_raise(&pc, 1);
    host_expect_u32("IRQ 1 before 3", pending_vector(), 0x09);
    pc_raise(&pc, 12);
    host_expect_u32("still 1 before the slave's", pending_vector(), 0x09);
    pc_raise(&pc, 0);
    host_expect_u32("0 before everything", pending_vector(), 0x08);
}

static void test_in_service(void)
{
    Vm vm;
    GuestRegs regs;

    vmhost_fake_start(&vm, &fake, NULL, 0);
    memset(&regs, 0, sizeof(regs));
    regs.ss = 0x2000;
    regs.esp = 0x0100;
    regs.cs = 0x1234;
    regs.eip = 0x0010;
    regs.eflags = CPU_FLAG_INTERRUPT | CPU_FLAG_TRAP | CPU_FLAG_CARRY;
    fake.memory[0x09 * 4] = 0x78;
    fake.memory[0x09 * 4 + 1] = 0x56;
    fake.memory[0x09 * 4 + 2] = 0x34;
    fake.memory[0x09 * 4 + 3] = 0x12;

    pc_start(&pc, at(0));
    out(0x21, 0x00);
    pc_raise(&pc, 1);
    host_expect("delivered", pc_deliver(&pc, &vm, &regs));
    host_expect_u32("to INT 9's handler", regs.cs, 0x1234);
    host_expect_u32("its offset", regs.eip, 0x5678);
    host_expect_u32("IF and TF cleared", regs.eflags & (CPU_FLAG_INTERRUPT | CPU_FLAG_TRAP), 0);
    host_expect_u32("three words pushed", regs.esp, 0x00FA);
    host_expect_u32("IP on top", fake.memory[0x200FA] | (fake.memory[0x200FB] << 8), 0x0010);
    host_expect_u32("then CS", fake.memory[0x200FC] | (fake.memory[0x200FD] << 8), 0x1234);
    host_expect_u32("then FLAGS as they were", fake.memory[0x200FE] | (fake.memory[0x200FF] << 8),
                    CPU_FLAG_INTERRUPT | CPU_FLAG_TRAP | CPU_FLAG_CARRY);
    host_expect("nothing more while interrupts are off", !pc_deliver(&pc, &vm, &regs));

    out(0x20, 0x0B);
    host_expect_u32("OCW3: the in-service register", in(0x20), 0x02);
    pc_raise(&pc, 3);
    host_expect("3 waits behind 1 in service", pending_vector() == 0);
    pc_raise(&pc, 0);
    host_expect_u32("0 goes before 1 in service", pending_vector(), 0x08);
    out(0x20, 0x20);
    host_expect_u32("a non-specific EOI ends 1", in(0x20), 0x00);
    host_expect_u32("then 0 is still first", pending_vector(), 0x08);
    out(0x20, 0x0A);
    host_expect_u32("OCW3: the requests again", in(0x20), 0x09);

    regs.eflags = 0;
    host_expect("interrupts off: the window is wanted", pc_wants_window(&pc, &regs));
    regs.eflags = CPU_FLAG_INTERRUPT;
    host_expect("on: no window", !pc_wants_window(&pc, &regs));
}

static void test_specific_eoi_and_mask(void)
{
    Vm vm;
    GuestRegs regs;

    vmhost_fake_start(&vm, &fake, NULL, 0);
    memset(&regs, 0, sizeof(regs));
    regs.ss = 0x2000;
    regs.esp = 0x0100;
    regs.eflags = CPU_FLAG_INTERRUPT;

    pc_start(&pc, at(0));
    out(0x21, 0x00);
    pc_raise(&pc, 4);
    host_expect("4 delivered", pc_deliver(&pc, &vm, &regs));
    regs.eflags = CPU_FLAG_INTERRUPT;
    pc_raise(&pc, 1);
    host_expect("1 delivered over it", pc_deliver(&pc, &vm, &regs));
    out(0x20, 0x0B);
    host_expect_u32("1 and 4 in service", in(0x20), 0x12);
    host_expect_u32("1 and 4 for a box to name", pc_in_service(&pc), 0x0012);
    out(0x20, 0x64);
    host_expect_u32("a specific EOI ends 4 only", in(0x20), 0x02);
    out(0x20, 0x20);
    host_expect_u32("the next ends 1", in(0x20), 0x00);

    out(0x21, 0x08);
    pc_raise(&pc, 3);
    host_expect("3 masked waits", pending_vector() == 0);
    out(0x21, 0x00);
    host_expect_u32("unmasked, it comes", pending_vector(), 0x0B);
}

static void test_slave(void)
{
    Vm vm;
    GuestRegs regs;

    vmhost_fake_start(&vm, &fake, NULL, 0);
    memset(&regs, 0, sizeof(regs));
    regs.ss = 0x2000;
    regs.esp = 0x0100;
    regs.eflags = CPU_FLAG_INTERRUPT;

    pc_start(&pc, at(0));
    pc_raise(&pc, PC_IRQ_MOUSE);
    host_expect_u32("IRQ 12 through the cascade", pending_vector(), 0x74);
    host_expect("delivered", pc_deliver(&pc, &vm, &regs));
    out(0xA0, 0x0B);
    out(0x20, 0x0B);
    host_expect_u32("in service on the slave", in(0xA0), 0x10);
    host_expect_u32("and the cascade on the master", in(0x20), 0x04);
    host_expect_u32("for a box to name, 12 alone", pc_in_service(&pc), 0x1000);
    out(0xA0, 0x20);
    out(0x20, 0x20);
    host_expect_u32("both ended", in(0xA0) | in(0x20), 0);

    pc_raise(&pc, 9);
    host_expect("9 masked by Windows 95's 8Eh", pending_vector() == 0);
}

/* A card goes by which of its lines was opened last. */
static void test_openings(void)
{
    pc_start(&pc, at(0));
    host_expect_u32("5 is closed", pc_opened(&pc, 5), 0);
    host_expect("2 is open since the start", pc_lets(&pc, 2) && pc_opened(&pc, 2) == 0);
    out(0x21, 0x98);
    host_expect("5 opened", pc_opened(&pc, 5) != 0);
    out(0x21, 0x18);
    host_expect("7 after it", pc_opened(&pc, 7) > pc_opened(&pc, 5));
    out(0xA1, 0x8C);
    host_expect("9 after both, on the slave", pc_opened(&pc, 9) > pc_opened(&pc, 7));
    out(0x21, 0x1C);
    host_expect_u32("9 closed with the cascade", pc_opened(&pc, 9), 0);
    host_expect("a write that opens none leaves them",
                pc_opened(&pc, 7) > pc_opened(&pc, 5) && pc_opened(&pc, 5) != 0);
    out(0x21, 0x3C);
    host_expect_u32("5 closed again", pc_opened(&pc, 5), 0);
    out(0x21, 0x1C);
    host_expect("and opened after 7", pc_opened(&pc, 5) > pc_opened(&pc, 7));
    out(0x21, 0xFF);
    out(0x21, 0x5F);
    host_expect("two at once", pc_opened(&pc, 5) != 0 && pc_opened(&pc, 5) == pc_opened(&pc, 7));
}

static void test_initialization(void)
{
    pc_start(&pc, at(0));
    out(0x20, 0x11);
    out(0x21, 0x50);
    out(0x21, 0x04);
    out(0x21, 0x01);
    host_expect_u32("ICW1 cleared the mask", in(0x21), 0);
    pc_raise(&pc, 2 + 1);
    host_expect_u32("the new base", pending_vector(), 0x53);
    out(0x21, 0xFF);
    host_expect_u32("then OCW1 masks", in(0x21), 0xFF);
}

static void test_timer(void)
{
    Vm vm;
    GuestRegs regs;

    vmhost_fake_start(&vm, &fake, NULL, 0);
    memset(&regs, 0, sizeof(regs));
    regs.ss = 0x2000;
    regs.esp = 0x0100;

    pc_start(&pc, at(0));
    host_expect_u32("a run up to the next tick", pc_longest_run(&pc), TICK_MS);
    pc_advance(&pc, at(54));
    host_expect("not yet at 54 ms", pending_vector() == 0);
    pc_advance(&pc, at(55));
    host_expect_u32("a tick at 55 ms", pending_vector(), 0x08);

    /* Six ticks more with interrupts off: one request, the rest lost, as on a PC (D1BIOS). */
    pc_advance(&pc, at(55 + 6 * TICK_MS));
    regs.eflags = CPU_FLAG_INTERRUPT;
    host_expect("a tick delivered", pc_deliver(&pc, &vm, &regs));
    regs.eflags = CPU_FLAG_INTERRUPT;
    host_expect("not two before its EOI", !pc_deliver(&pc, &vm, &regs));
    host_expect("a port of the PC's", pc_port_out(&pc, 0x20, 0x20, at(385)));
    host_expect("the others lost", pending_vector() == 0);

    /* A quarter of the count: a tick within 14 ms, where the full count had none at 54. */
    pc_start(&pc, at(0));
    host_expect("mode", pc_port_out(&pc, 0x43, 0x36, at(0)));
    host_expect("low byte", pc_port_out(&pc, 0x40, 0x00, at(0)));
    host_expect("high byte", pc_port_out(&pc, 0x40, 0x40, at(0)));
    pc_advance(&pc, at(14));
    host_expect_u32("a tick at 14 ms", pending_vector(), 0x08);
    /* 16,704 counts less 16,384 leaves 320: the next tick is 16,064 away, 13.5 ms. */
    host_expect_u32("a run up to the next", pc_longest_run(&pc), 14);
}

/* At @p now: a port written at an earlier moment is a clock that went round. */
static void set_divisor(uint16_t divisor, uint32_t now)
{
    host_expect("a mode", pc_port_out(&pc, 0x43, 0x36, now));
    host_expect("its low half", pc_port_out(&pc, 0x40, (uint8_t) divisor, now));
    host_expect("its high half", pc_port_out(&pc, 0x40, (uint8_t) (divisor >> 8), now));
}

/* The timer's requests taken and ended until none is left, @p most at the most. */
static uint32_t take_ticks(uint32_t most)
{
    uint32_t taken = 0;

    while (taken < most && pending_vector() == 0x08) {
        pc_acknowledge(&pc);
        host_expect("not two before its EOI", pending_vector() == 0);
        out(0x20, 0x20);
        taken++;
    }

    return taken;
}

/* D3TMR: every tick of a fast timer comes, though the clock moves past ten of them at once. */
static void test_fast_ticks(void)
{
    pc_start(&pc, at(0));
    set_divisor(1193, at(0));
    host_expect_u32("a run of a millisecond", pc_longest_run(&pc), 1);
    pc_advance(&pc, at(10));
    host_expect_u32("ten in 10 ms", take_ticks(100), 10);
    pc_advance(&pc, at(20));
    host_expect_u32("ten in the next", take_ticks(100), 10);

    /* Interrupts off while the clock moves on: the first alone, as at the BIOS's rate. */
    pc_advance(&pc, at(30));
    pc_advance(&pc, at(40));
    host_expect_u32("a request that waited past a move", take_ticks(100), 1);

    /* Three of ten taken when it moves: no time for so many, and one is left. */
    pc_advance(&pc, at(50));
    host_expect_u32("three taken", take_ticks(3), 3);
    pc_advance(&pc, at(60));
    host_expect_u32("the others lost but one", take_ticks(100), 1);

    /* A new count owes nothing of the last one's, but for the request made. */
    pc_advance(&pc, at(70));
    set_divisor(0, at(70));
    host_expect_u32("the request alone", take_ticks(100), 1);

    /* Looked at more often than they are taken, none is lost before a step has gone by. */
    set_divisor(1193, at(100));
    for (uint32_t now = 101; now <= 105; now++) {
        pc_advance(&pc, at(now));
    }
    host_expect_u32("all five", take_ticks(100), 5);
    for (uint32_t now = 106; now <= 126; now++) {
        pc_advance(&pc, at(now));
    }
    host_expect("those of twenty lost but the last few", take_ticks(100) < 10);
}

/* The time so many counts after the start, on a timer of 6000 counts that starts there. */
static uint32_t start_kept(void)
{
    uint32_t start = at(0);

    pc_start(&pc, start);
    set_divisor(6000, start);

    return start;
}

/*
 * A tick found due while the guest's interrupts are off is not requested at
 * once: it waits for the program's next look at the count.
 */
static void test_kept_ticks(void)
{
    uint32_t start = start_kept();
    uint8_t low = 0;

    pc_advance_running(&pc, start + 5990, true);
    host_expect("none due yet", pending_vector() == 0);
    host_expect_u32("a run to the tick", pc_longest_run(&pc), 1);
    pc_advance_running(&pc, start + 6010, true);
    host_expect("kept back", pending_vector() == 0);
    host_expect_u32("the next look at the clock is soon", pc_longest_run(&pc), 1);
    pc_advance_running(&pc, start + 6100, false);
    host_expect("still, the interrupts on again", pending_vector() == 0);
    host_expect("the program latches the count", pc_port_out(&pc, 0x43, 0x00, start + 6200));
    host_expect_u32("and has its tick with it", pending_vector(), 0x08);
    host_expect("the count's low byte", pc_port_in(&pc, 0x40, start + 6200, &low));
    host_expect_u32("200 counts into the next period", low, (6000 - 200) & 0xFF);
    host_expect_u32("the one tick", take_ticks(100), 1);

    /* Half a period at the most, whether the interrupts are on or off. */
    start = start_kept();
    pc_advance_running(&pc, start + 6000, true);
    pc_advance_running(&pc, start + 6000 + 2982, true);
    host_expect("a count short of 2.5 ms", pending_vector() == 0);
    pc_advance_running(&pc, start + 6000 + 2983, true);
    host_expect_u32("2.5 ms", take_ticks(100), 1);
    set_divisor(1000, start + 10000);
    pc_advance_running(&pc, start + 11000, true);
    pc_advance_running(&pc, start + 11499, true);
    host_expect("a count short of half its period", pending_vector() == 0);
    pc_advance_running(&pc, start + 11500, true);
    host_expect_u32("half its period", take_ticks(100), 1);

    /* Those that fall due meanwhile come with it: none is lost, none comes twice. */
    start = start_kept();
    pc_advance_running(&pc, start + 13000, true);
    host_expect("two at once, kept", pending_vector() == 0);
    pc_advance(&pc, start + 13010);
    host_expect_u32("both when the guest waits", take_ticks(100), 2);
    pc_advance(&pc, start + 13020);
    host_expect_u32("and no more", take_ticks(100), 0);
}

/* What is not kept back: the BIOS's own tick, and any with the interrupts on or one in service. */
static void test_ticks_at_once(void)
{
    uint32_t start = start_kept();

    pc_advance_running(&pc, start + 6000, false);
    host_expect_u32("the interrupts on", take_ticks(100), 1);

    start = start_kept();
    pc_raise(&pc, PC_IRQ_KEYBOARD);
    pc_acknowledge(&pc);
    pc_advance_running(&pc, start + 6000, true);
    host_expect_u32("a handler at work", pending_vector(), 0x08);

    start = at(0);
    pc_start(&pc, start);
    pc_advance_running(&pc, start + FULL_COUNT, true);
    host_expect_u32("the BIOS's own rate", pending_vector(), 0x08);

    /* One that waits already is not the first: what follows is behind it, as ever. */
    start = start_kept();
    pc_advance(&pc, start + 6000);
    pc_advance_running(&pc, start + 12000, true);
    host_expect_u32("two", take_ticks(100), 2);
}

/* A line that goes down takes its request along, but for one that is taken already. */
static void test_lowered(void)
{
    pc_start(&pc, at(0));
    out(0x21, 0x00);
    out(0xA1, 0x00);
    pc_raise(&pc, 5);
    pc_raise(&pc, 7);
    pc_raise(&pc, 10);
    pc_lower(&pc, 10);
    host_expect_u32("the slave's is gone", pending_vector(), 0x0D);
    pc_lower(&pc, 5);
    host_expect_u32("and the master's, no other", pending_vector(), 0x0F);
    pc_acknowledge(&pc);
    pc_lower(&pc, 7);
    host_expect_u32("one in service stays there", pc_in_service(&pc), 1U << 7);
}

/* A PC's BIOS ends an interrupt that nobody has hooked, and masks its line. */
static void test_unclaimed(void)
{
    pc_start(&pc, at(0));
    out(0x21, 0x00);
    pc_raise(&pc, 5);
    pc_raise(&pc, 7);
    host_expect("not in service yet: a program's own INT", !pc_unclaimed(&pc, 0x0D));
    pc_acknowledge(&pc);
    host_expect("5 in service holds 7 back", pending_vector() == 0);
    host_expect("nobody's", pc_unclaimed(&pc, 0x0D));
    host_expect_u32("its line masked", in(0x21), 0x20);
    host_expect_u32("ended, and 7 can come", pending_vector(), 0x0F);
    host_expect("once", !pc_unclaimed(&pc, 0x0D));

    pc_start(&pc, at(0));
    out(0xA1, 0x00);
    pc_raise(&pc, 10);
    pc_acknowledge(&pc);
    host_expect("one of the slave's", pc_unclaimed(&pc, 0x72));
    host_expect_u32("masked there", in(0xA1), 0x04);
    host_expect_u32("and ended on both", pc_in_service(&pc) | pc.master.isr, 0);

    /* The vectors a program has moved the controller to are the interrupts' then, 08h its own. */
    pc_start(&pc, at(0));
    out(0x20, 0x11);
    out(0x21, 0x50);
    out(0x21, 0x04);
    out(0x21, 0x01);
    pc_raise(&pc, 3);
    pc_acknowledge(&pc);
    host_expect("not the old vector's", !pc_unclaimed(&pc, 0x0B));
    host_expect("the new one's", pc_unclaimed(&pc, 0x53));
    host_expect("no controller's", !pc_unclaimed(&pc, 0x21));
}

/* The BIOS's tick is 65536 counts of those taken, however many interrupts pass them on. */
static void test_whole_ticks(void)
{
    uint32_t taken = 0;

    pc_start(&pc, at(0));
    host_expect("none at the start", !pc_whole_tick(&pc));
    pc_advance(&pc, at(55));
    (void) take_ticks(1);
    host_expect("one of the BIOS's own is one", pc_whole_tick(&pc));
    host_expect("and no more", !pc_whole_tick(&pc));
    pc_raise(&pc, 1);
    pc_acknowledge(&pc);
    out(0x20, 0x20);
    host_expect("a key's interrupt is none", !pc_whole_tick(&pc));

    set_divisor(1193, at(55));
    for (uint32_t now = 60; !pc_whole_tick(&pc) && taken < 1000; now += 10) {
        pc_advance(&pc, at(now));
        taken += take_ticks(1);
    }
    /* 54 of 1193 are 64422. */
    host_expect_u32("the 55th makes one", taken, 55);

    /* Half a second with none passed on: one is owed, not nine. */
    for (uint32_t now = 600; now <= 1100; now += 10) {
        pc_advance(&pc, at(now));
        (void) take_ticks(100);
    }
    host_expect("one", pc_whole_tick(&pc));
    host_expect("no second", !pc_whole_tick(&pc));
    pc_advance(&pc, at(1110));
    (void) take_ticks(1);
    host_expect("the rest of it kept", pc_whole_tick(&pc));
}

/* The count latched and read as programs read it. */
static uint32_t count_at(uint32_t now)
{
    uint8_t low = 0;
    uint8_t high = 0;

    host_expect("latch", pc_port_out(&pc, 0x43, 0x00, now));
    host_expect("low", pc_port_in(&pc, 0x40, now, &low));
    host_expect("high", pc_port_in(&pc, 0x40, now, &high));

    return low | ((uint32_t) high << 8);
}

/*
 * The count falls by one at each of the timer's own steps, and starts again
 * where the interrupt comes: a program that makes a time of the two never
 * finds the count started again and the interrupt not there.
 */
static void test_counts(void)
{
    uint8_t low = 0;
    uint8_t high = 0;

    pc_start(&pc, at(0));
    host_expect_u32("20 ms gone", count_at(at(20)), FULL_COUNT - 23863U);
    host_expect_u32("one more", count_at(at(20) + 1U), FULL_COUNT - 23864U);
    host_expect("a latch", pc_port_out(&pc, 0x43, 0x00, at(20) + 100U));
    host_expect("another before it is read", pc_port_out(&pc, 0x43, 0x00, at(20) + 200U));
    host_expect("low", pc_port_in(&pc, 0x40, at(21), &low));
    host_expect("high", pc_port_in(&pc, 0x40, at(22), &high));
    host_expect_u32("the first one's count", low | ((uint32_t) high << 8),
                    FULL_COUNT - 23863U - 100U);

    /* 200 interrupts a second. */
    set_divisor(5966, at(30));
    host_expect_u32("a count gone by the first look", count_at(at(30)), 5965);
    host_expect_u32("the last", count_at(at(30) + 5965U), 1);
    host_expect("no interrupt with it", pending_vector() == 0);
    host_expect_u32("the first again", count_at(at(30) + 5966U), 5966);
    host_expect_u32("and the interrupt", take_ticks(100), 1);
    host_expect_u32("on it goes", count_at(at(30) + 3U * 5966U + 2U), 5964);
    host_expect_u32("with the two since then", take_ticks(100), 2);

    /* The clock stands still, and the program looks on; then the clock goes on by its own time. */
    set_divisor(5966, at(60));
    (void) take_ticks(100);
    host_expect_u32("a look", count_at(at(60) + 5000U), 966);
    host_expect_u32("another in the same count", count_at(at(60) + 5000U), 965);
    host_expect_u32("and another", count_at(at(60) + 5000U), 964);
    pc_advance(&pc, at(60) + 5001U);
    host_expect("no tick of a clock that is behind", pending_vector() == 0);
    host_expect_u32("still behind", count_at(at(60) + 5001U), 963);
    host_expect_u32("the clock's own time", count_at(at(60) + 5100U), 866);
    for (uint32_t look = 0; look < 20000U; look++) {
        (void) count_at(at(60) + 5100U);
    }
    host_expect_u32("as many ticks as a step has, no more", take_ticks(100), 2);
    host_expect_u32("and the clock's own time again", count_at(at(60) + 4U * 5966U + 7U), 5959);
}

/* IRQ1 delivered as the processor takes it, so that it is in service; the frame dropped. */
static void take_irq1(Vm *vm, GuestRegs *regs)
{
    regs->ss = 0x2000;
    regs->esp = 0x0100;
    regs->eflags = CPU_FLAG_INTERRUPT;
    host_expect("IRQ1 delivered", pc_deliver(&pc, vm, regs));
    host_expect_u32("through INT 9", regs->cs, 0x1234);
}

/* ADR-309: the 8042's bytes, one at a time, each raising IRQ1 once the last one's INT 9 ended. */
static void test_keyboard(void)
{
    Vm vm;
    GuestRegs regs;

    vmhost_fake_start(&vm, &fake, NULL, 0);
    memset(&regs, 0, sizeof(regs));
    fake.memory[0x09 * 4 + 2] = 0x34;
    fake.memory[0x09 * 4 + 3] = 0x12;
    pc_start(&pc, at(0));
    host_expect_u32("64h at rest", in(0x64), 0x14);
    host_expect("a press queued", pc_key(&pc, 0x1E, false, true));
    host_expect("an extended release", pc_key(&pc, 0x48, true, false));
    host_expect("nothing latched before the PC moves", pending_vector() == 0);
    pc_advance(&pc, at(0));
    host_expect_u32("IRQ1 for the first byte", pending_vector(), 0x09);
    host_expect_u32("64h: a byte to read", in(0x64), 0x15);
    take_irq1(&vm, &regs);
    host_expect_u32("60h gives it", in(0x60), 0x1E);
    host_expect_u32("and keeps it", in(0x60), 0x1E);
    host_expect_u32("64h empty again", in(0x64), 0x14);
    pc_advance(&pc, at(0));
    host_expect("no next byte while INT 9 is in service", pending_vector() == 0);
    host_expect_u32("none latched behind it", in(0x64), 0x14);
    host_expect_u32("60h still the first", in(0x60), 0x1E);
    out(0x20, 0x20);
    pc_advance(&pc, at(0));
    host_expect_u32("after the EOI, the next", pending_vector(), 0x09);
    take_irq1(&vm, &regs);
    host_expect_u32("E0 first", in(0x60), 0xE0);
    out(0x20, 0x20);
    pc_advance(&pc, at(0));
    take_irq1(&vm, &regs);
    host_expect_u32("then the release", in(0x60), 0xC8);
    out(0x20, 0x20);
    pc_advance(&pc, at(0));
    host_expect("the controller idle", pc_keyboard_idle(&pc));

    out(0x60, 0xED);
    pc_advance(&pc, at(0));
    take_irq1(&vm, &regs);
    host_expect_u32("a command acknowledged", in(0x60), 0xFA);
    out(0x20, 0x20);

    host_expect("Pause whole", pc_key_pause(&pc));
    host_expect("Ctrl+Break whole", pc_key_break(&pc));
    for (uint32_t i = 0; i < PC_KEYBOARD_QUEUE - 11U; i++) {
        host_expect("filled", pc_key(&pc, 0x10, false, true));
    }
    host_expect("a key that does not fit is not queued", !pc_key(&pc, 0x48, true, true));
    host_expect("one byte still fits", pc_key(&pc, 0x10, false, true));
}

void test_vmhost_pc(void)
{
    test_start();
    test_priority();
    test_in_service();
    test_specific_eoi_and_mask();
    test_slave();
    test_openings();
    test_initialization();
    test_timer();
    test_fast_ticks();
    test_kept_ticks();
    test_ticks_at_once();
    test_lowered();
    test_unclaimed();
    test_whole_ticks();
    test_counts();
    test_keyboard();
}
