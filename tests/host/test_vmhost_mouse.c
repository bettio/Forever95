/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * INT 33h's driver (ADR-316) held to what Windows 95's DOS box answered
 * D1MOU in a window: the resets, the version and sensitivities, positions in
 * cells of 8 on a plane of 640 by 200, mickeys by 000Fh's ratio, the buttons'
 * counts, ranges kept but not holding the pointer, and the handler's calls,
 * one at a time and one a tick at most.
 */
#include <string.h>

#include "host_test.h"
#include "mouse.h"
#include "vmhost_fake.h"

#define HANDLER_AT 0x0241U
#define START 1000U

static Vm vm;
static VmhostFake fake;
static DosMouse mouse;

static GuestRegs call(uint16_t ax, uint16_t bx, uint16_t cx, uint16_t dx)
{
    GuestRegs regs;

    memset(&regs, 0, sizeof(regs));
    regs.eax = ax;
    regs.ebx = bx;
    regs.ecx = cx;
    regs.edx = dx;
    regs.es = 0x1234;
    host_expect("a call the driver knows", mouse_call(&mouse, &vm, &regs, HANDLER_AT));

    return regs;
}

static void start(void)
{
    vmhost_fake_start(&vm, &fake, NULL, 0);
    mouse_start(&mouse);
}

static void test_resets(void)
{
    GuestRegs regs;

    start();
    regs = call(0x0000, 0, 0, 0);
    host_expect_u32("0000h: present", regs.eax & 0xFFFFU, 0xFFFF);
    host_expect_u32("0000h: two buttons", regs.ebx & 0xFFFFU, 2);
    regs = call(0x0021, 0, 0, 0);
    host_expect_u32("0021h: present", regs.eax & 0xFFFFU, 0xFFFF);
    regs = call(0x0024, 0, 0, 0);
    host_expect_u32("0024h: AX kept", regs.eax & 0xFFFFU, 0x0024);
    host_expect_u32("0024h: version 8.30", regs.ebx & 0xFFFFU, 0x0830);
    host_expect_u32("0024h: PS/2 on IRQ 0", regs.ecx & 0xFFFFU, 0x0400);
    regs = call(0x001B, 0, 0, 0);
    host_expect_u32("001Bh: across", regs.ebx & 0xFFFFU, 50);
    host_expect_u32("001Bh: down", regs.ecx & 0xFFFFU, 50);
    host_expect_u32("001Bh: threshold", regs.edx & 0xFFFFU, 0);
    (void) call(0x001A, 50, 50, 50);
    regs = call(0x001B, 0, 0, 0);
    host_expect_u32("001Ah's threshold kept", regs.edx & 0xFFFFU, 50);
    regs = call(0x0003, 0, 0, 0);
    host_expect_u32("after a reset: x", regs.ecx & 0xFFFFU, 320);
    host_expect_u32("after a reset: y", regs.edx & 0xFFFFU, 96);

    /* 50 rows: the plane twice as high from the reset on. */
    mouse_record(&mouse, 10, 49, 0);
    regs = call(0x0003, 0, 0, 0);
    host_expect_u32("held on 25 rows", regs.edx & 0xFFFFU, 192);
    fake.memory[0x484] = 49;
    (void) call(0x0000, 0, 0, 0);
    regs = call(0x0003, 0, 0, 0);
    host_expect_u32("the middle of 50 rows", regs.edx & 0xFFFFU, 200);
    mouse_record(&mouse, 10, 49, 0);
    regs = call(0x0003, 0, 0, 0);
    host_expect_u32("the last of 50 rows", regs.edx & 0xFFFFU, 392);
}

static void test_positions(void)
{
    GuestRegs regs;

    start();
    (void) call(0x0004, 0, 320, 100);
    regs = call(0x0003, 0, 0, 0);
    host_expect_u32("0004h (320,100): x", regs.ecx & 0xFFFFU, 320);
    host_expect_u32("0004h (320,100): its cell's y", regs.edx & 0xFFFFU, 96);
    mouse_record(&mouse, 10, 5, 0);
    regs = call(0x0003, 0, 0, 0);
    host_expect_u32("a record's cell: x", regs.ecx & 0xFFFFU, 80);
    host_expect_u32("a record's cell: y", regs.edx & 0xFFFFU, 40);
    mouse_record(&mouse, 200, 60, 0);
    regs = call(0x0003, 0, 0, 0);
    host_expect_u32("past the plane: x", regs.ecx & 0xFFFFU, 632);
    host_expect_u32("past the plane: y", regs.edx & 0xFFFFU, 192);
    (void) call(0x0007, 0, 80, 239);
    (void) call(0x0008, 0, 40, 119);
    mouse_record(&mouse, 58, 20, 0);
    regs = call(0x0003, 0, 0, 0);
    host_expect_u32("ranges do not hold the pointer: x", regs.ecx & 0xFFFFU, 464);
    host_expect_u32("ranges do not hold the pointer: y", regs.edx & 0xFFFFU, 160);
}

static void test_mickeys(void)
{
    GuestRegs regs;

    start();
    mouse_record(&mouse, 40, 12, 0);
    (void) call(0x000B, 0, 0, 0);
    mouse_record(&mouse, 41, 13, 0);
    regs = call(0x000B, 0, 0, 0);
    host_expect_u32("8 mickeys a cell across", regs.ecx & 0xFFFFU, 8);
    host_expect_u32("16 mickeys a cell down", regs.edx & 0xFFFFU, 16);
    regs = call(0x000B, 0, 0, 0);
    host_expect_u32("000Bh empties its counts", regs.ecx & 0xFFFFU, 0);
    (void) call(0x000F, 0, 16, 32);
    mouse_record(&mouse, 39, 12, 0);
    regs = call(0x000B, 0, 0, 0);
    host_expect_u32("by 000Fh's ratio, back two cells", regs.ecx & 0xFFFFU, 0xFFE0);
    host_expect_u32("by 000Fh's ratio, up a cell", regs.edx & 0xFFFFU, 0xFFE0);
}

static void test_buttons(void)
{
    GuestRegs regs;

    start();
    mouse_record(&mouse, 41, 12, MOUSE_LEFT);
    mouse_record(&mouse, 42, 12, 0);
    mouse_record(&mouse, 43, 12, MOUSE_RIGHT);
    regs = call(0x0005, 0, 0, 0);
    host_expect_u32("0005h: AX the buttons down now", regs.eax & 0xFFFFU, MOUSE_RIGHT);
    host_expect_u32("0005h: one left press", regs.ebx & 0xFFFFU, 1);
    host_expect_u32("0005h: at its cell", regs.ecx & 0xFFFFU, 328);
    regs = call(0x0005, 0, 0, 0);
    host_expect_u32("0005h: counted once", regs.ebx & 0xFFFFU, 0);
    regs = call(0x0006, 0, 0, 0);
    host_expect_u32("0006h: one left release", regs.ebx & 0xFFFFU, 1);
    host_expect_u32("0006h: where it was let go", regs.ecx & 0xFFFFU, 336);
    regs = call(0x0005, 1, 0, 0);
    host_expect_u32("0005h: one right press", regs.ebx & 0xFFFFU, 1);
    host_expect_u32("0005h: the right's cell", regs.ecx & 0xFFFFU, 344);
}

static void test_handler(void)
{
    GuestRegs regs;
    uint16_t offset = 0;
    uint16_t segment = 0;

    start();
    mouse_record(&mouse, 30, 10, 0);
    host_expect("no handler, nothing due", !mouse_due(&mouse, START));
    memset(&regs, 0, sizeof(regs));
    regs.eax = 0x000C;
    regs.ecx = 0x001F;
    regs.edx = 0x0A37;
    regs.es = 0x101E;
    host_expect("000Ch", mouse_call(&mouse, &vm, &regs, HANDLER_AT));
    host_expect("000Ch keeps AX", (regs.eax & 0xFFFFU) == 0x000C);
    host_expect("the handler's offset in the ROM",
                cpu_read16(&vm, 0xF000, HANDLER_AT, &offset) && offset == 0x0A37);
    host_expect("the handler's segment in the ROM",
                cpu_read16(&vm, 0xF000, HANDLER_AT + 2U, &segment) && segment == 0x101E);
    host_expect("events before 000Ch are not the handler's", !mouse_due(&mouse, START));
    mouse_record(&mouse, 32, 11, MOUSE_LEFT);
    host_expect("a move and a press: due", mouse_due(&mouse, START));
    mouse_entered(&mouse, START);
    host_expect("one call at a time", !mouse_due(&mouse, START + 100U));
    memset(&regs, 0, sizeof(regs));
    mouse_arguments(&mouse, &regs);
    host_expect_u32("AX: moved and left pressed", regs.eax & 0xFFFFU, 0x0003);
    host_expect_u32("BX: the left down", regs.ebx & 0xFFFFU, MOUSE_LEFT);
    host_expect_u32("CX", regs.ecx & 0xFFFFU, 256);
    host_expect_u32("DX", regs.edx & 0xFFFFU, 88);
    host_expect_u32("SI: the mickeys across since the reset", regs.esi & 0xFFFFU, 0xFFC0);
    host_expect_u32("DI: down", regs.edi & 0xFFFFU, 0xFFF0);
    mouse_returned(&mouse);
    mouse_record(&mouse, 33, 11, MOUSE_LEFT);
    host_expect("a tick at most: not within it", !mouse_due(&mouse, START + 10U));
    host_expect("a tick after, due", mouse_due(&mouse, START + 55U));
    (void) call(0x000C, 0, 0, 0);
    mouse_record(&mouse, 34, 11, 0);
    host_expect("mask 0: never due", !mouse_due(&mouse, START + 200U));
}

static void test_unknown(void)
{
    GuestRegs regs;

    start();
    memset(&regs, 0, sizeof(regs));
    regs.eax = 0x0010;
    host_expect("a call not built is not the driver's",
                !mouse_call(&mouse, &vm, &regs, HANDLER_AT));
}

void test_vmhost_mouse(void)
{
    test_resets();
    test_positions();
    test_mickeys();
    test_buttons();
    test_handler();
    test_unknown();
}
