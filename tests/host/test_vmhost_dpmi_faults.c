/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A DPMI client's processor exceptions (ADR-341) on the fake backend. What a
 * handler finds and which faults come to one is held by D3EXC's own run
 * (run.dpmi_exc16 and run.dpmi_exc32); here is what that leaves out: the
 * whole frame and what lies above it, one that the handler changes or lays
 * elsewhere, an exception inside another, a handler that goes on to the one
 * before it, what each vector does with no handler, and no room for a frame.
 */
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <stdint.h>

#include "dpmi.h"
#include "dpmi_state.h"
#include "host_test.h"
#include "segments.h"
#include "vmhost_fake.h"

#define FAULT_PSP 0x1000U
#define FAULT_DATA 0x1200U
#define FAULT_AREA 0x1400U
#define FAULT_SP 0x0800U
/* Real mode's handlers, each vector its offset. */
#define REAL_HANDLERS 0x3000U
#define DIVIDE 0U
#define BREAKPOINT 3U
#define OVERFLOW 4U
#define PROTECTION 13U
#define HANDLER 0x4321U
#define FAULT_ERROR 0x1234FFF4U
/* The frame's fields as the handler finds them, its return address the first two. */
#define FIELD_RETURN 0U
#define FIELD_RETURN_CS 1U
#define FIELD_ERROR 2U
#define FIELD_IP 3U
#define FIELD_CS 4U
#define FIELD_FLAGS 5U
#define FIELD_SP 6U
#define FIELD_SS 7U
#define FIELDS 8U
#define ROOM_ABOVE 32U

static Vm vm;
static VmhostFake fake;
static Dos dos;
static DosMemory chain;
static Dpmi dpmi;
static uint32_t fault_takes;
/* Which of the host's requests for its own memory finds none, counted from 1. */
static uint32_t fault_take_fails;
/* The client's code, where its exceptions come. */
static GuestRegs client;

static void *fault_take(void *context, uint32_t size)
{
    (void) context;

    return ++fault_takes == fault_take_fails ? NULL : calloc(1, size);
}

static void fault_give(void *context, void *memory)
{
    (void) context;
    free(memory);
}

static const DpmiOs fault_os = {fault_take, fault_give, NULL};
static const DosOs fault_dos_os = {0};
static const DpmiAmounts fault_amounts = {0, DPMI_NO_LIMIT};

static void fault_begin(bool wide)
{
    cpu_next_t next;

    free(vm.segments);
    vmhost_fake_start(&vm, &fake, NULL, 0);
    vm.low = true;
    fault_takes = 0;
    fault_take_fails = 0;
    dos_start(&vm, &dos, &fault_dos_os, NULL, FAULT_PSP);
    dpmi_start(&dpmi, &fault_os, NULL, &dos, &chain, &fault_amounts);
    host_expect("the host's code laid", dpmi_lay(&vm));
    for (uint32_t vector = 0; vector < DPMI_EXCEPTIONS; vector++) {
        dpmi_set_real_vector(&vm, (uint8_t) vector, (REAL_HANDLERS << 16) | vector);
    }
    memset(&client, 0, sizeof(client));
    client.eax = wide ? 1U : 0U;
    client.esp = FAULT_SP;
    client.eip = DPMI_AT_ENTRY + 1U;
    client.cs = DOS_STUB_SEGMENT;
    client.ds = FAULT_DATA;
    client.ss = FAULT_DATA;
    client.es = FAULT_AREA;
    client.eflags = 0x0202;
    host_expect("a client", dpmi_halt(&dpmi, &vm, &client, &next) && vm.mode == CpuModeProtected);
    client.eax = 0x11121314U;
    client.ebx = 0x21222324U;
    client.ecx = 0x31323334U;
    client.edx = 0x41424344U;
    client.esi = 0x51525354U;
    client.edi = 0x61626364U;
    client.ebp = 0x71727374U;
    client.fs = client.es;
    client.gs = client.cs;
    client.eip = 0x00050100U;
    client.eflags = 0x00000B47U;
}

/* 0203h: exception @p vector's handler at @p offset of the client's code. */
static void fault_handle(uint8_t vector, uint16_t selector, uint32_t offset)
{
    GuestRegs regs = client;
    cpu_next_t next = CpuStop;

    regs.eax = 0x0203;
    regs.ebx = vector;
    regs.ecx = selector;
    regs.edx = offset;
    host_expect("0203h", dpmi_interrupt(&dpmi, &vm, 0x31, &regs, &next) && next == CpuGoOn);
    host_expect_u32("a handler taken", regs.eflags & CPU_FLAG_CARRY, 0);
}

static cpu_next_t fault_at(uint8_t vector, uint32_t error, GuestRegs *regs)
{
    const CpuEvent event = {vector, error, 0};
    cpu_next_t next = CpuStop;

    host_expect("the host's to serve", dpmi_fault(&dpmi, &vm, &event, regs, &next));

    return next;
}

static uint32_t field_width(void)
{
    return vm.wide ? 4U : 2U;
}

/* A field of the frame at @p regs's stack, as wide as the client. */
static uint32_t field(const GuestRegs *regs, uint32_t at)
{
    uint32_t place = regs->esp + at * field_width();
    uint16_t low = 0;
    uint16_t high = 0;

    host_expect("a field read", cpu_read16(&vm, regs->ss, place, &low) &&
                                    (!vm.wide || cpu_read16(&vm, regs->ss, place + 2U, &high)));

    return low | ((uint32_t) high << 16);
}

static void set_field(const GuestRegs *regs, uint32_t at, uint32_t value)
{
    uint32_t place = regs->esp + at * field_width();

    host_expect("a field written",
                cpu_write16(&vm, regs->ss, place, (uint16_t) value) &&
                    (!vm.wide || cpu_write16(&vm, regs->ss, place + 2U, (uint16_t) (value >> 16))));
}

/* The handler's far return, through the ROM's HLT. */
static cpu_next_t fault_ends(GuestRegs *regs)
{
    cpu_next_t next = CpuStop;

    regs->esp += 2U * field_width();
    regs->cs = dpmi_stub_selector(&dpmi);
    regs->eip = DPMI_AT_RETURN + 1U;
    host_expect("the host's code", dpmi_halt(&dpmi, &vm, regs, &next));

    return next;
}

/* The HLT of @p vector's default handler, come to by a jump. */
static cpu_next_t fault_goes_on(uint8_t vector, GuestRegs *regs)
{
    cpu_next_t next = CpuStop;

    regs->cs = dpmi_stub_selector(&dpmi);
    regs->eip = DPMI_AT_FAULTS + vector + 1U;
    host_expect("the host's code", dpmi_halt(&dpmi, &vm, regs, &next));

    return next;
}

static uint32_t half(uint32_t value)
{
    return vm.wide ? value : value & 0xFFFFU;
}

/* The program ended by @p vector, its registers those of the code at fault. */
static void fault_ended(const char *what, cpu_next_t next, uint32_t vector, const GuestRegs *regs)
{
    host_expect(what, next == CpuStop && dos.faulted);
    host_expect_u32("by the exception's number", dos.fault_vector, vector);
    host_expect("where it was", memcmp(regs, &client, sizeof(client)) == 0);
    dos.faulted = false;
}

static void test_fault_frame(bool wide)
{
    uint8_t above[ROOM_ABOVE];
    uint8_t filled[ROOM_ABOVE + 0x40U];
    GuestRegs expected;
    GuestRegs regs;
    uint32_t top;

    fault_begin(wide);
    if (!wide) {
        /* What the frame has no room for stays as it was. */
        client.esp |= 0x00AB0000U;
        client.eflags |= 0x00200000U;
    }
    top = DPMI_STACK_SIZE - ROOM_ABOVE;
    memset(filled, 0xEE, sizeof(filled));
    host_expect("rubbish on the stack",
                cpu_write(&vm, dpmi.client->stack_selector, DPMI_STACK_SIZE - sizeof(filled),
                          filled, sizeof(filled)));
    fault_handle(PROTECTION, client.cs, wide ? 0x00060000U | HANDLER : HANDLER);
    regs = client;
    host_expect("a handler", fault_at(PROTECTION, FAULT_ERROR, &regs) == CpuGoOn);
    host_expect("in protected mode", vm.mode == CpuModeProtected);
    host_expect_u32("its code", regs.cs, client.cs);
    host_expect_u32("the handler", regs.eip, wide ? 0x00060000U | HANDLER : HANDLER);
    host_expect_u32("the host's stack", regs.ss, dpmi.client->stack_selector);
    host_expect_u32("its place", regs.esp, top - FIELDS * field_width());
    host_expect_u32("the way back", field(&regs, FIELD_RETURN), DPMI_AT_RETURN);
    host_expect_u32("by the ROM's selector", field(&regs, FIELD_RETURN_CS),
                    dpmi.client->rom_selector);
    host_expect_u32("the error code", field(&regs, FIELD_ERROR), half(FAULT_ERROR));
    host_expect_u32("where it was", field(&regs, FIELD_IP), half(client.eip));
    host_expect_u32("its code segment", field(&regs, FIELD_CS), client.cs);
    host_expect_u32("the flags", field(&regs, FIELD_FLAGS), half(client.eflags));
    host_expect_u32("the stack", field(&regs, FIELD_SP), half(client.esp));
    host_expect_u32("its segment", field(&regs, FIELD_SS), client.ss);
    memset(filled, 0, sizeof(filled));
    host_expect("above it", cpu_read(&vm, regs.ss, top, above, sizeof(above)));
    host_expect("zeros", memcmp(above, filled, sizeof(above)) == 0);
    expected = client;
    expected.cs = regs.cs;
    expected.eip = regs.eip;
    expected.ss = regs.ss;
    expected.esp = regs.esp;
    expected.eflags = 0x00000847U;
    host_expect("no other register changed, the interrupts and the step off",
                memcmp(&regs, &expected, sizeof(regs)) == 0);

    /* The code goes on elsewhere, with a register, the flags and the stack the handler's choice. */
    expected = client;
    regs.eax = 0xE1E2E3E4U;
    regs.ds = client.es;
    set_field(&regs, FIELD_IP, 0x00070222U);
    set_field(&regs, FIELD_CS, client.es);
    set_field(&regs, FIELD_FLAGS, 0x00000246U);
    set_field(&regs, FIELD_SP, 0x00000700U);
    set_field(&regs, FIELD_SS, client.gs);
    expected.eax = regs.eax;
    expected.ds = regs.ds;
    expected.eip = wide ? 0x00070222U : 0x00050222U;
    expected.cs = client.es;
    expected.eflags = wide ? 0x00000246U : 0x00200246U;
    expected.esp = wide ? 0x00000700U : 0x00AB0700U;
    expected.ss = client.gs;
    host_expect("back", fault_ends(&regs) == CpuGoOn && dpmi.level == NULL);
    host_expect("as the frame and the handler say", memcmp(&regs, &expected, sizeof(regs)) == 0);
}

/* A handler that goes to a stack of its own first, and returns from a copy of the frame there. */
static void test_fault_frame_moved(void)
{
    GuestRegs expected;
    GuestRegs regs;

    fault_begin(true);
    fault_handle(PROTECTION, client.cs, HANDLER);
    regs = client;
    host_expect("a handler", fault_at(PROTECTION, 0, &regs) == CpuGoOn);
    regs.ss = client.ds;
    regs.esp = 0x0500;
    set_field(&regs, FIELD_ERROR, 0);
    set_field(&regs, FIELD_IP, 0x0333);
    set_field(&regs, FIELD_CS, client.cs);
    set_field(&regs, FIELD_FLAGS, 0x0202);
    set_field(&regs, FIELD_SP, 0x0740);
    set_field(&regs, FIELD_SS, client.ss);
    expected = client;
    expected.eip = 0x0333;
    expected.eflags = 0x0202;
    expected.esp = 0x0740;
    host_expect("back", fault_ends(&regs) == CpuGoOn && dpmi.level == NULL);
    host_expect("as the copy says", memcmp(&regs, &expected, sizeof(regs)) == 0);

    regs = client;
    host_expect("a handler", fault_at(PROTECTION, 0, &regs) == CpuGoOn);
    regs.ss = 0;
    host_expect("back with no frame", fault_ends(&regs) == CpuStop);
    host_expect("the program ends", dos.faulted && dos.fault_vector == 12);
}

static void test_fault_inside(void)
{
    GuestRegs first;
    GuestRegs regs;

    fault_begin(true);
    fault_handle(PROTECTION, client.cs, HANDLER);
    fault_handle(14, client.cs, 0x5432);
    first = client;
    host_expect("the first", fault_at(PROTECTION, 0, &first) == CpuGoOn);
    regs = first;
    host_expect("the second", fault_at(14, 4, &regs) == CpuGoOn);
    host_expect_u32("its own handler", regs.eip, 0x5432);
    host_expect_u32("on the same stack", regs.ss, first.ss);
    host_expect_u32("below", regs.esp, first.esp - ROOM_ABOVE - FIELDS * 4U);
    host_expect_u32("its error code", field(&regs, FIELD_ERROR), 4);
    host_expect("back in the first", fault_ends(&regs) == CpuGoOn);
    host_expect("as it was", memcmp(&regs, &first, sizeof(regs)) == 0);
    host_expect("and in the client", fault_ends(&regs) == CpuGoOn);
    host_expect("as it was", memcmp(&regs, &client, sizeof(regs)) == 0);

    /* The second one's handler left by a jump into the first's, which then returns. */
    regs = client;
    host_expect("the first", fault_at(PROTECTION, 0, &regs) == CpuGoOn);
    first = regs;
    host_expect("the second", fault_at(14, 4, &regs) == CpuGoOn);
    host_expect("back from the first", fault_ends(&first) == CpuGoOn);
    host_expect("in the client", memcmp(&first, &client, sizeof(first)) == 0);
    host_expect("nothing left to go on", dpmi.level == NULL);
}

/* With no handler, each vector: real mode's own are interrupts, any other the program's end. */
static void test_fault_unhandled(void)
{
    GuestRegs regs;
    uint32_t ended = 0;
    cpu_next_t next;

    for (uint8_t vector = 0; vector < DPMI_EXCEPTIONS; vector++) {
        fault_begin(true);
        regs = client;
        next = fault_at(vector, FAULT_ERROR, &regs);
        if (vector > 7U || vector == 6U) {
            fault_ended("ended", next, vector, &regs);
            ended++;
            continue;
        }
        host_expect("real mode's", next == CpuGoOn && vm.mode == CpuModeReal);
        host_expect("its handler", regs.cs == REAL_HANDLERS && regs.eip == vector);

        fault_begin(true);
        dpmi_handler_set(dpmi.client, vector, (DpmiAddress) {HANDLER, client.cs});
        regs = client;
        host_expect("an interrupt's handler", fault_at(vector, FAULT_ERROR, &regs) == CpuGoOn);
        host_expect("in protected mode", vm.mode == CpuModeProtected && regs.eip == HANDLER);
        host_expect_u32("on the client's stack", regs.ss, client.ss);
        host_expect_u32("with an INT's frame", regs.esp, client.esp - 12U);
        host_expect_u32("the fault's place in it", field(&regs, 0), client.eip);
        host_expect_u32("the interrupts off", regs.eflags & CPU_FLAG_INTERRUPT, 0);
    }
    host_expect_u32("that many end it", ended, 25);

    fault_begin(true);
    vm.mode = CpuModeReal;
    regs = client;
    host_expect("real mode's are not the host's",
                !dpmi_fault(&dpmi, &vm, &(const CpuEvent) {PROTECTION, 0, 0}, &regs, &next));
}

/* INT 3 and INTO are exceptions first; another INT with an exception's number is none. */
static void test_fault_traps(void)
{
    static const uint8_t traps[] = {BREAKPOINT, OVERFLOW};
    GuestRegs regs;
    cpu_next_t next = CpuStop;

    for (uint32_t at = 0; at < sizeof(traps); at++) {
        fault_begin(true);
        dpmi_handler_set(dpmi.client, traps[at], (DpmiAddress) {0x9999, client.cs});
        fault_handle(traps[at], client.cs, HANDLER);
        regs = client;
        host_expect("INT", dpmi_interrupt(&dpmi, &vm, traps[at], &regs, &next) && next == CpuGoOn);
        host_expect_u32("the exception's handler", regs.eip, HANDLER);
        host_expect_u32("on the host's stack", regs.ss, dpmi.client->stack_selector);
        host_expect_u32("no error code", field(&regs, FIELD_ERROR), 0);
    }

    fault_begin(true);
    fault_handle(DIVIDE, client.cs, HANDLER);
    regs = client;
    host_expect("INT 0", dpmi_interrupt(&dpmi, &vm, DIVIDE, &regs, &next) && next == CpuGoOn);
    host_expect("real mode's", vm.mode == CpuModeReal && regs.eip == DIVIDE);
}

/* A handler that goes on to the one 0202h named: what the exception had been without it. */
static void test_fault_goes_on(bool wide)
{
    GuestRegs expected;
    GuestRegs regs;
    cpu_next_t next;

    fault_begin(wide);
    fault_handle(PROTECTION, client.cs, HANDLER);
    regs = client;
    host_expect("a handler", fault_at(PROTECTION, 0, &regs) == CpuGoOn);
    next = fault_goes_on(PROTECTION, &regs);
    fault_ended("on to the end", next, PROTECTION, &regs);
    host_expect("nothing left to go on", dpmi.level == NULL);

    /* INT 3's goes on in real mode, and from there where the frame was changed to say. */
    fault_begin(wide);
    fault_handle(BREAKPOINT, client.cs, HANDLER);
    regs = client;
    host_expect("INT 3", dpmi_interrupt(&dpmi, &vm, BREAKPOINT, &regs, &next));
    set_field(&regs, FIELD_IP, 0x00050444U);
    host_expect("on to real mode", fault_goes_on(BREAKPOINT, &regs) == CpuGoOn);
    host_expect("its INT 3", vm.mode == CpuModeReal && regs.eip == BREAKPOINT);
    regs.esp += 6U;
    regs.eflags = client.eflags;
    regs.cs = DOS_STUB_SEGMENT;
    regs.eip = DPMI_AT_RETURN + 1U;
    host_expect("back", dpmi_halt(&dpmi, &vm, &regs, &next) && next == CpuGoOn);
    expected = client;
    expected.eip = 0x00050444U;
    host_expect("in the client", vm.mode == CpuModeProtected);
    host_expect("where the frame said", memcmp(&regs, &expected, sizeof(regs)) == 0);

    /* Put back, it is no handler. */
    fault_begin(wide);
    fault_handle(PROTECTION, client.cs, HANDLER);
    fault_handle(PROTECTION, dpmi.client->rom_selector, DPMI_AT_FAULTS + PROTECTION);
    regs = client;
    next = fault_at(PROTECTION, 0, &regs);
    fault_ended("none set", next, PROTECTION, &regs);
    fault_handle(PROTECTION, dpmi.client->rom_selector, DPMI_AT_FAULTS + PROTECTION + 1U);
    regs = client;
    host_expect("another's is one", fault_at(PROTECTION, 0, &regs) == CpuGoOn);
    fault_handle(PROTECTION, client.cs, DPMI_AT_FAULTS + PROTECTION);
    regs = client;
    host_expect("and so is the client's code there", fault_at(PROTECTION, 0, &regs) == CpuGoOn);

    /* Its stack gone, there is no frame to go back by. */
    regs = client;
    regs.ss = 0;
    host_expect("no frame", fault_goes_on(PROTECTION, &regs) == CpuStop);
    host_expect("the program ends", dos.faulted && dos.fault_vector == 12);
    regs = client;
    regs.cs = dpmi_stub_selector(&dpmi);
    regs.eip = DPMI_AT_FAULTS + DPMI_EXCEPTIONS + 1U;
    host_expect("nothing past them", !dpmi_halt(&dpmi, &vm, &regs, &next));
}

/* No room for the frame: the program ends by the exception itself, where it came. */
static void test_fault_no_room(void)
{
    GuestRegs regs;
    cpu_next_t next;

    fault_begin(true);
    fault_handle(PROTECTION, client.cs, HANDLER);
    fault_take_fails = fault_takes + 1U;
    regs = client;
    next = fault_at(PROTECTION, 0, &regs);
    fault_ended("no memory for what is to go on", next, PROTECTION, &regs);

    /* Inside a handler that left the host's stack for one too small, by the frame or the way back.
     */
    for (uint32_t esp = 0; esp < 64U; esp += 4U) {
        fault_begin(true);
        fault_handle(PROTECTION, client.cs, HANDLER);
        regs = client;
        host_expect("a handler", fault_at(PROTECTION, 0, &regs) == CpuGoOn);
        client = regs;
        client.ss = client.es;
        client.esp = esp;
        regs = client;
        next = fault_at(PROTECTION, 0, &regs);
        fault_ended("no room", next, PROTECTION, &regs);
        host_expect("the first one's level left", dpmi.level != NULL && dpmi.level->under == NULL);
    }
}

void test_vmhost_dpmi_faults(void)
{
    test_fault_frame(false);
    test_fault_frame(true);
    test_fault_frame_moved();
    test_fault_inside();
    test_fault_unhandled();
    test_fault_traps();
    test_fault_goes_on(false);
    test_fault_goes_on(true);
    test_fault_no_room();
    free(vm.segments);
    vm.segments = NULL;
}
