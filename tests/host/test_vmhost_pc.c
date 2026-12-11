/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * DOSHOST's PC (pc.c): the controllers' priority, masks, EOI, OCW3 and
 * initialization, the slave through the cascade, delivery as a processor
 * delivers, the timer's period, its backlog, reprogramming and counts, and
 * the deadline a run is given.
 */
#include "host_test.h"

#include <string.h>

#include "pc.h"
#include "vmhost_fake.h"

#define START 1000U
#define TICK_MS 55U

static VmhostFake fake;
static Pc pc;

static uint8_t pending_vector(void)
{
    uint8_t vector = 0;

    return pc_pending(&pc, &vector) ? vector : 0;
}

static uint8_t in(uint16_t port)
{
    uint8_t value = 0;

    host_expect("a port of the PC's", pc_port_in(&pc, port, START, &value));

    return value;
}

static void out(uint16_t port, uint8_t value)
{
    host_expect("a port of the PC's", pc_port_out(&pc, port, value, START));
}

static void test_start(void)
{
    pc_start(&pc, START);
    host_expect_u32("the master's mask, as Windows 95's", in(0x21), 0xB8);
    host_expect_u32("the slave's", in(0xA1), 0x8E);
    host_expect_u32("nothing requested", in(0x20), 0);
    host_expect("nothing pending", pending_vector() == 0);
    host_expect("not a port of the PC's", !pc_port_out(&pc, 0x61, 0, START));
}

static void test_priority(void)
{
    pc_start(&pc, START);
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

    pc_start(&pc, START);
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

    pc_start(&pc, START);
    out(0x21, 0x00);
    pc_raise(&pc, 4);
    host_expect("4 delivered", pc_deliver(&pc, &vm, &regs));
    regs.eflags = CPU_FLAG_INTERRUPT;
    pc_raise(&pc, 1);
    host_expect("1 delivered over it", pc_deliver(&pc, &vm, &regs));
    out(0x20, 0x0B);
    host_expect_u32("1 and 4 in service", in(0x20), 0x12);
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

    pc_start(&pc, START);
    pc_raise(&pc, PC_IRQ_MOUSE);
    host_expect_u32("IRQ 12 through the cascade", pending_vector(), 0x74);
    host_expect("delivered", pc_deliver(&pc, &vm, &regs));
    out(0xA0, 0x0B);
    out(0x20, 0x0B);
    host_expect_u32("in service on the slave", in(0xA0), 0x10);
    host_expect_u32("and the cascade on the master", in(0x20), 0x04);
    out(0xA0, 0x20);
    out(0x20, 0x20);
    host_expect_u32("both ended", in(0xA0) | in(0x20), 0);

    pc_raise(&pc, 9);
    host_expect("9 masked by Windows 95's 8Eh", pending_vector() == 0);
}

static void test_initialization(void)
{
    pc_start(&pc, START);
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

    pc_start(&pc, START);
    host_expect_u32("the next tick", pc_deadline(&pc, START), START + TICK_MS);
    pc_advance(&pc, START + 54);
    host_expect("not yet at 54 ms", pending_vector() == 0);
    pc_advance(&pc, START + 55);
    host_expect_u32("a tick at 55 ms", pending_vector(), 0x08);

    /* Six ticks more with interrupts off: one request, the rest lost, as on a PC (D1BIOS). */
    pc_advance(&pc, START + 55 + 6 * TICK_MS);
    regs.eflags = CPU_FLAG_INTERRUPT;
    host_expect("a tick delivered", pc_deliver(&pc, &vm, &regs));
    regs.eflags = CPU_FLAG_INTERRUPT;
    host_expect("not two before its EOI", !pc_deliver(&pc, &vm, &regs));
    host_expect("a port of the PC's", pc_port_out(&pc, 0x20, 0x20, START + 385));
    host_expect("the others lost", pending_vector() == 0);

    /* A quarter of the count: a tick within 14 ms, where the full count had none at 54. */
    pc_start(&pc, START);
    host_expect("mode", pc_port_out(&pc, 0x43, 0x36, START));
    host_expect("low byte", pc_port_out(&pc, 0x40, 0x00, START));
    host_expect("high byte", pc_port_out(&pc, 0x40, 0x40, START));
    host_expect_u32("a quarter of the period", pc.timer.period, 13731);
    pc_advance(&pc, START + 14);
    host_expect_u32("a tick at 14 ms", pending_vector(), 0x08);
    /* 14,000 us less 13,731 leaves 269 owed: the next tick is 13,462 us away, 14 ms by the clock.
     */
    host_expect_u32("the next deadline within its period", pc_deadline(&pc, START + 14),
                    START + 14 + 14);
}

static void test_counts(void)
{
    uint16_t last = 0xFFFF;
    bool falling = true;

    pc_start(&pc, START);
    pc_advance(&pc, START + 20);
    for (uint32_t read = 0; read < 16; read++) {
        uint8_t low = 0;
        uint8_t high = 0;

        host_expect("latch", pc_port_out(&pc, 0x43, 0x00, START + 20));
        host_expect("low", pc_port_in(&pc, 0x40, START + 20, &low));
        host_expect("high", pc_port_in(&pc, 0x40, START + 20, &high));

        uint16_t count = (uint16_t) (low | (high << 8));

        if (read > 0 && count >= last) {
            falling = false;
        }
        last = count;
    }
    host_expect("every latched count below the last", falling);
    host_expect("about 20 ms gone: some 23,864 counts", last < 65536U - 23800U);
}

void test_vmhost_pc(void)
{
    test_start();
    test_priority();
    test_in_service();
    test_specific_eoi_and_mask();
    test_slave();
    test_initialization();
    test_timer();
    test_counts();
}
