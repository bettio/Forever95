/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The DPMI host (ADR-337) on the fake backend: its code in the ROM, the
 * switch and what it leaves when it cannot be made, the way to real mode's
 * handlers and back for a call and for the machine's own interrupt, INT 21h
 * served where it stands, a client inside another, the end and what it gives
 * back. What INT 31h answers is held by D3SEL's own run (run.dpmi_sel16 and
 * run.dpmi_sel32); here is only what a run cannot see: a table that fills,
 * and memory that runs out.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bios.h"
#include "dpmi.h"
#include "dpmi_state.h"
#include "host_test.h"
#include "machine.h"
#include "mouse.h"
#include "segments.h"
#include "vmhost_fake.h"

#define DPMI_PSP 0x1000U
#define DPMI_CODE_SEGMENT 0x1100U
#define DPMI_DATA_SEGMENT 0x1200U
#define DPMI_STACK_SEGMENT 0x1300U
#define DPMI_AREA_SEGMENT 0x1400U
#define DPMI_ENVIRONMENT 0x0F01U
#define DPMI_ENVIRONMENT_SIZE 0x0CU
#define DPMI_CALLED_FROM 0x0123U
#define DPMI_SP 0x0800U
#define DPMI_OLD_BREAK 0x20003456U
#define DPMI_OLD_CRITICAL 0x20003478U
#define DPMI_HANDLER_SEGMENT 0x3000U
#define DPMI_HANDLER_OFFSET 0x0010U
#define DPMI_VECTOR 0x66U

static Vm vm;
static VmhostFake fake;
static Dos dos;
static Dpmi dpmi;
/* DOS's chain, which only the memory calls walk (host.vmhost_dpmi_memory). */
static DosMemory dpmi_chain;
static const DpmiAmounts dpmi_amounts = {0, DPMI_NO_LIMIT};
static uint32_t dpmi_held;
static uint32_t dpmi_takes;
/* Which of the host's requests for memory finds none, counted from 1; 0 for none of them. */
static uint32_t dpmi_take_fails;
static uint32_t dpmi_dos_calls;
static uint16_t dpmi_dos_area;
/* What DOS's next call does: the carry set, or the wait of a call made again. */
static bool dpmi_dos_fails;
static bool dpmi_dos_waits;

static void *dpmi_test_take(void *context, uint32_t size)
{
    (void) context;
    if (++dpmi_takes == dpmi_take_fails) {
        return NULL;
    }
    dpmi_held++;

    return calloc(1, size);
}

static void dpmi_test_give(void *context, void *memory)
{
    (void) context;
    dpmi_held--;
    free(memory);
}

static bool dpmi_dos_interrupt(void *context, Vm *guest, uint8_t vector, GuestRegs *regs,
                               cpu_next_t *next_out)
{
    (void) context;
    host_expect_u32("DOS's own call", vector, 0x21);
    dpmi_dos_calls++;
    dpmi_dos_area = dos.dta_segment;
    /* As 1Ah would, the area moved to where the client asks. */
    dos.dta_segment = 0x0107;
    dos.dta_offset = 0x00012345;
    if (dpmi_dos_fails) {
        regs->eflags |= CPU_FLAG_CARRY;
    }
    if (dpmi_dos_waits) {
        machine_call_again(guest, regs, regs->cs == dpmi_stub_selector(&dpmi));
    }
    *next_out = CpuGoOn;

    return true;
}

/* What the host said it has not built, the last of it. */
static char dpmi_said[24];
static uint32_t dpmi_says;

static void dpmi_dos_stub(void *context, const char *name)
{
    (void) context;
    dpmi_says++;
    (void) snprintf(dpmi_said, sizeof(dpmi_said), "%s", name);
}

static const DpmiOs dpmi_test_os = {dpmi_test_take, dpmi_test_give, NULL};
static const DosOs dpmi_dos_os = {.interrupt = dpmi_dos_interrupt, .stub = dpmi_dos_stub};

static uint32_t dpmi_vector(uint8_t vector)
{
    uint16_t offset = 0;
    uint16_t segment = 0;

    host_expect("a vector read", cpu_low_read16(&vm, 0, vector * 4U, &offset) &&
                                     cpu_low_read16(&vm, 0, vector * 4U + 2U, &segment));

    return ((uint32_t) segment << 16) | offset;
}

static void dpmi_set_vector(uint8_t vector, uint32_t handler)
{
    host_expect("a vector laid",
                cpu_low_write16(&vm, 0, vector * 4U, (uint16_t) handler) &&
                    cpu_low_write16(&vm, 0, vector * 4U + 2U, (uint16_t) (handler >> 16)));
}

static uint16_t dpmi_psp_environment(void)
{
    uint16_t environment = 0;

    host_expect("the PSP read", cpu_low_read16(&vm, DPMI_PSP, 0x2C, &environment));

    return environment;
}

/* A real-mode program and its environment, no client yet, no table. */
static void dpmi_begin(void)
{
    free(vm.segments);
    vmhost_fake_start(&vm, &fake, NULL, 0);
    vm.low = true;
    dpmi_held = 0;
    dpmi_takes = 0;
    dpmi_take_fails = 0;
    dpmi_dos_calls = 0;
    dpmi_dos_fails = false;
    dpmi_dos_waits = false;
    dpmi_says = 0;
    dos_start(&vm, &dos, &dpmi_dos_os, NULL, DPMI_PSP);
    dpmi_start(&dpmi, &dpmi_test_os, NULL, &dos, &dpmi_chain, &dpmi_amounts);
    host_expect("the host's code laid", dpmi_lay(&vm));
    /* The environment's block, whose header says 'M' and how many paragraphs it has. */
    fake.memory[(DPMI_ENVIRONMENT - 1U) * 16U] = 'M';
    host_expect("the environment's block",
                cpu_low_write16(&vm, DPMI_ENVIRONMENT - 1U, 3, DPMI_ENVIRONMENT_SIZE) &&
                    cpu_low_write16(&vm, DPMI_PSP, 0x2C, DPMI_ENVIRONMENT));
    dpmi_set_vector(DPMI_BREAK, DPMI_OLD_BREAK);
    dpmi_set_vector(DPMI_CRITICAL, DPMI_OLD_CRITICAL);
    dpmi_set_vector(DPMI_VECTOR, ((uint32_t) DPMI_HANDLER_SEGMENT << 16) | DPMI_HANDLER_OFFSET);
}

/* The registers at the HLT of the entry, the far call's return address on the stack. */
static GuestRegs dpmi_called(uint32_t eax, uint16_t ss)
{
    GuestRegs regs;

    memset(&regs, 0, sizeof(regs));
    regs.eax = eax;
    regs.ebx = 0xB0B1B2B3U;
    regs.esp = 0x77770000U | (DPMI_SP - 4U);
    regs.eip = DPMI_AT_ENTRY + 1U;
    regs.eflags = 0x00007247U;
    regs.cs = DOS_STUB_SEGMENT;
    regs.ds = DPMI_DATA_SEGMENT;
    regs.es = DPMI_AREA_SEGMENT;
    regs.fs = 0x0040;
    regs.gs = 0x0041;
    regs.ss = ss;
    host_expect("the return address",
                cpu_low_write16(&vm, ss, DPMI_SP - 4U, DPMI_CALLED_FROM) &&
                    cpu_low_write16(&vm, ss, DPMI_SP - 2U, DPMI_CODE_SEGMENT));

    return regs;
}

static GuestRegs dpmi_switched(uint32_t eax)
{
    GuestRegs regs = dpmi_called(eax, DPMI_DATA_SEGMENT);
    cpu_next_t next = CpuStop;

    host_expect("the entry is the host's", dpmi_halt(&dpmi, &vm, &regs, &next));
    host_expect("and it goes on", next == CpuGoOn);
    host_expect("in protected mode", vm.mode == CpuModeProtected);

    return regs;
}

static void dpmi_segment(const char *what, uint16_t selector, uint32_t low, uint32_t high)
{
    CpuDescriptor descriptor = {0, 0};

    host_expect(what, cpu_segment_get(&vm, selector, &descriptor));
    host_expect_u32("its low half", descriptor.low, low);
    host_expect_u32("its high half", descriptor.high, high);
}

static uint32_t dpmi_selectors_taken(void)
{
    uint32_t count = 0;

    for (uint32_t index = 0; index < CPU_SELECTORS; index++) {
        count += cpu_selector_taken(&vm, CPU_SELECTOR(index)) ? 1U : 0U;
    }

    return count;
}

static void test_dpmi_code(void)
{
    dpmi_begin();
    for (uint32_t at = DPMI_AT_ENTRY; at < DPMI_ROM_END; at++) {
        uint32_t code = 0xF4;

        if (at == DPMI_AT_REAL_BREAK + 1U || at == DPMI_AT_REAL_CRITICAL + 1U) {
            code = 0xCF;
        } else if (at == DPMI_AT_STATE + 1U || at == DPMI_AT_REAL_MOUSE + 1U ||
                   at == DPMI_AT_CALLBACK + 1U || at == DPMI_AT_VENDOR + 1U) {
            code = 0xCB;
        }
        host_expect_u32("a HLT, the two stubs' IRET or a far procedure's RETF",
                        fake.memory[0xF0000U + at], code);
    }
}

static void test_dpmi_found(void)
{
    GuestRegs regs;

    dpmi_begin();
    memset(&regs, 0, sizeof(regs));
    regs.eax = 0x12341687U;
    host_expect("answered in real mode", dpmi_found(&vm, &regs));
    host_expect_u32("there", regs.eax, 0x12340000U);
    host_expect_u32("the entry's segment", regs.es, DOS_STUB_SEGMENT);
    host_expect_u32("the entry", regs.edi, DPMI_AT_ENTRY);
    regs.eax = 0x1688;
    host_expect("no other call", !dpmi_found(&vm, &regs));
    (void) dpmi_switched(0);
    regs.eax = 0x1687;
    host_expect("not from protected mode", !dpmi_found(&vm, &regs));
}

/*
 * The selectors in Windows 95's order: a 16-bit client's stack for handlers
 * the first of all, 0087h; a 32-bit client's data the first, its handlers'
 * stack out of the way.
 */
static void test_dpmi_switch(void)
{
    GuestRegs regs;

    dpmi_begin();
    regs = dpmi_switched(0xA0A10000U);
    host_expect_u32("where the call came from", regs.eip, DPMI_CALLED_FROM);
    host_expect_u32("the stack popped, its upper half gone", regs.esp, DPMI_SP);
    host_expect_u32("EAX as it was", regs.eax, 0xA0A10000U);
    host_expect_u32("EBX as it was", regs.ebx, 0xB0B1B2B3U);
    host_expect_u32("the flags less IOPL, NT and the carry", regs.eflags, 0x00000246U);
    host_expect_u32("DS", regs.ds, 0x008F);
    host_expect_u32("SS the same", regs.ss, 0x008F);
    host_expect_u32("CS", regs.cs, 0x0097);
    host_expect_u32("ES the PSP", regs.es, 0x009F);
    host_expect_u32("FS null", regs.fs, 0);
    host_expect_u32("GS null", regs.gs, 0);
    host_expect_u32("the environment by selector", dpmi_psp_environment(), 0x00A7);
    host_expect("a 16-bit client", !vm.wide);
    dpmi_segment("the handlers' stack", 0x0087, 0x00000FFFU, 0x0000F240U);
    dpmi_segment("the data", 0x008F, 0x2000FFFFU, 0x0000F201U);
    dpmi_segment("the code", 0x0097, 0x1000FFFFU, 0x0000FA01U);
    dpmi_segment("the PSP", 0x009F, 0x000000FFU, 0x0000F201U);
    dpmi_segment("the environment, its block's size", 0x00A7, 0xF01000BFU, 0x0000F200U);
    host_expect_u32("^C's vector the host's", dpmi_vector(DPMI_BREAK), 0xF0000308U);
    host_expect_u32("the critical error's too", dpmi_vector(DPMI_CRITICAL), 0xF000030AU);

    dpmi_begin();
    regs = dpmi_switched(1);
    host_expect("a 32-bit client", vm.wide);
    host_expect_u32("DS the first", regs.ds, 0x0087);
    host_expect_u32("CS the second", regs.cs, 0x008F);
    dpmi_segment("its data is Big", 0x0087, 0x2000FFFFU, 0x0040F201U);
    dpmi_segment("its code is not", 0x008F, 0x1000FFFFU, 0x0000FA01U);
    dpmi_segment("its handlers' stack", 0x0FFF, 0x00000FFFU, 0x0040F240U);
}

/* A stack of its own gets a selector of its own, and an environment given back none. */
static void test_dpmi_switch_apart(void)
{
    GuestRegs regs;
    cpu_next_t next;

    dpmi_begin();
    host_expect("no environment", cpu_low_write16(&vm, DPMI_PSP, 0x2C, 0));
    dos.dta_segment = 0x1500;
    dos.dta_offset = 0x0044;
    regs = dpmi_called(1, DPMI_STACK_SEGMENT);
    host_expect("switched", dpmi_halt(&dpmi, &vm, &regs, &next) && vm.mode == CpuModeProtected);
    host_expect_u32("DS", regs.ds, 0x0087);
    host_expect_u32("SS the next", regs.ss, 0x008F);
    dpmi_segment("the stack's", 0x008F, 0x3000FFFFU, 0x0040F201U);
    host_expect_u32("then CS", regs.cs, 0x0097);
    host_expect_u32("then the PSP", regs.es, 0x009F);
    host_expect_u32("no environment still", dpmi_psp_environment(), 0);
    host_expect_u32("the transfer area's selector", dpmi.client->dta.selector, 0x00A7);
    dpmi_segment("its segment, as 0002h gives one", 0x00A7, 0x5000FFFFU, 0x0000F201U);
    host_expect_u32("and its offset", dpmi.client->dta.offset, 0x0044);
}

/* Whatever is not there, the program is back in real mode with the carry set, and nothing is kept.
 */
static void test_dpmi_switch_refused(void)
{
    GuestRegs regs;
    cpu_next_t next;
    uint32_t failed = 0;

    for (uint32_t at = 1; at < 16; at++) {
        dpmi_begin();
        dos.dta_segment = 0x1500;
        dpmi_take_fails = at;
        regs = dpmi_called(0, DPMI_DATA_SEGMENT);
        host_expect("served either way", dpmi_halt(&dpmi, &vm, &regs, &next));
        if (dpmi_takes < at) {
            break;
        }
        failed++;
        host_expect("in real mode", vm.mode == CpuModeReal && !vm.wide);
        host_expect_u32("the carry", regs.eflags & CPU_FLAG_CARRY, CPU_FLAG_CARRY);
        host_expect_u32("back where it called", regs.cs, DPMI_CODE_SEGMENT);
        host_expect_u32("its data", regs.ds, DPMI_DATA_SEGMENT);
        host_expect("no client", dpmi.client == NULL);
        host_expect_u32("nothing but the table kept", dpmi_held, vm.segments != NULL ? 1U : 0U);
        host_expect_u32("the vector as it was", dpmi_vector(DPMI_BREAK), DPMI_OLD_BREAK);
    }
    host_expect_u32("the table, the client, the area's selector", failed, 3);

    dpmi_begin();
    fake.refuse_sets = true;
    regs = dpmi_called(1, DPMI_DATA_SEGMENT);
    host_expect("the kernel takes no descriptor", dpmi_halt(&dpmi, &vm, &regs, &next));
    host_expect("in real mode", vm.mode == CpuModeReal);
    host_expect_u32("no selector kept", dpmi_selectors_taken(), 0);
    host_expect_u32("the stack's memory given back", fake.released, 1);
}

/*
 * An INT real mode serves: the handler finds the registers, on the stack in
 * the area, with the segment registers of the switch, and what it leaves in
 * them and in the arithmetic flags comes back.
 */
static void test_dpmi_reflection(void)
{
    GuestRegs client;
    GuestRegs regs;
    uint16_t word = 0;
    cpu_next_t next;

    dpmi_begin();
    client = dpmi_switched(1);
    client.eip = 0x00056789U;
    client.ebp = 0x71727374U;
    client.eflags = 0x00000202U;
    regs = client;
    host_expect("the host's", dpmi_interrupt(&dpmi, &vm, DPMI_VECTOR, &regs, &next));
    host_expect("in real mode now", vm.mode == CpuModeReal && next == CpuGoOn);
    host_expect_u32("the handler's segment", regs.cs, DPMI_HANDLER_SEGMENT);
    host_expect_u32("the handler", regs.eip, DPMI_HANDLER_OFFSET);
    host_expect_u32("its stack", regs.ss, DPMI_AREA_SEGMENT);
    host_expect_u32("three words down", regs.esp, DPMI_REAL_SP - 6U);
    host_expect_u32("its DS", regs.ds, DPMI_DATA_SEGMENT);
    host_expect_u32("its ES", regs.es, DPMI_AREA_SEGMENT);
    host_expect_u32("its FS", regs.fs, 0x0040);
    host_expect_u32("its GS", regs.gs, 0x0041);
    host_expect_u32("every bit of EBP", regs.ebp, 0x71727374U);
    host_expect_u32("interrupts off", regs.eflags & CPU_FLAG_INTERRUPT, 0);
    host_expect("the frame", cpu_low_read16(&vm, regs.ss, DPMI_REAL_SP - 6U, &word));
    host_expect_u32("goes back to the ROM", word, DPMI_AT_RETURN);
    host_expect("a word more", cpu_low_read16(&vm, regs.ss, DPMI_REAL_SP - 2U, &word));
    host_expect_u32("with the caller's flags", word, 0x0202);

    /* What its IRET leaves, its answers in the registers and its carry set. */
    regs.cs = DOS_STUB_SEGMENT;
    regs.eip = DPMI_AT_RETURN + 1U;
    regs.esp = DPMI_REAL_SP;
    regs.eax = 0x11112222U;
    regs.edi = 0x33334444U;
    regs.es = 0x5555;
    regs.eflags = 0x00023203U;
    host_expect("the return is the host's", dpmi_halt(&dpmi, &vm, &regs, &next));
    host_expect("in protected mode again", vm.mode == CpuModeProtected);
    host_expect_u32("EAX its answer", regs.eax, 0x11112222U);
    host_expect_u32("EDI too", regs.edi, 0x33334444U);
    host_expect_u32("past the INT", regs.eip, client.eip);
    host_expect_u32("the client's code", regs.cs, client.cs);
    host_expect_u32("its stack", regs.esp, client.esp);
    host_expect_u32("ES the client's", regs.es, client.es);
    host_expect_u32("the carry, and no more of the flags", regs.eflags, 0x00000203U);
    host_expect("nothing left to return to", dpmi.level == NULL);
}

/* The machine's interrupt takes nothing from what it came to, whatever its handler leaves. */
static void test_dpmi_delivery(void)
{
    GuestRegs client;
    GuestRegs regs;
    cpu_next_t next;

    dpmi_begin();
    regs = dpmi_called(0, DPMI_DATA_SEGMENT);
    host_expect("real mode's own", !dpmi_deliver(&dpmi, &vm, &regs, DPMI_VECTOR));
    host_expect("the switch", dpmi_halt(&dpmi, &vm, &regs, &next));
    regs.eflags |= CPU_FLAG_CARRY | CPU_FLAG_INTERRUPT;
    client = regs;
    host_expect("the host's", dpmi_deliver(&dpmi, &vm, &regs, DPMI_VECTOR));
    host_expect("in real mode", vm.mode == CpuModeReal);
    host_expect_u32("at the handler", regs.eip, DPMI_HANDLER_OFFSET);
    /* A second one inside it is real mode's to enter. */
    host_expect("not the host's in real mode", !dpmi_deliver(&dpmi, &vm, &regs, DPMI_VECTOR));
    regs.cs = DOS_STUB_SEGMENT;
    regs.eip = DPMI_AT_RETURN + 1U;
    regs.esp = DPMI_REAL_SP;
    regs.eax = 0xDEADBEEFU;
    regs.ds = 0;
    regs.eflags = 0;
    host_expect("the return", dpmi_halt(&dpmi, &vm, &regs, &next));
    host_expect("every register as it was", memcmp(&regs, &client, sizeof(regs)) == 0);
}

/*
 * Handlers that do not come back as they should: one that leaves its frame's
 * flags on the stack, as INT 25h's does, and one that never comes back, its
 * code gone on elsewhere and its stack used again.
 */
static void test_dpmi_returns(void)
{
    GuestRegs client;
    GuestRegs regs;
    cpu_next_t next;

    dpmi_begin();
    client = dpmi_switched(0);
    regs = client;
    host_expect("a call", dpmi_interrupt(&dpmi, &vm, DPMI_VECTOR, &regs, &next));
    regs.cs = DOS_STUB_SEGMENT;
    regs.eip = DPMI_AT_RETURN + 1U;
    regs.esp = DPMI_REAL_SP - 2U;
    host_expect("its return", dpmi_halt(&dpmi, &vm, &regs, &next));
    host_expect("in protected mode", vm.mode == CpuModeProtected);
    host_expect_u32("on the client's stack", regs.esp, client.esp);

    regs = client;
    regs.eip = 0x1111;
    host_expect("one that will not return", dpmi_interrupt(&dpmi, &vm, DPMI_VECTOR, &regs, &next));
    vm.mode = CpuModeProtected;
    regs = client;
    regs.eip = 0x2222;
    host_expect("the next", dpmi_interrupt(&dpmi, &vm, DPMI_VECTOR, &regs, &next));
    regs.cs = DOS_STUB_SEGMENT;
    regs.eip = DPMI_AT_RETURN + 1U;
    regs.esp = DPMI_REAL_SP;
    host_expect("which returns", dpmi_halt(&dpmi, &vm, &regs, &next));
    host_expect_u32("to its own caller", regs.eip, 0x2222);
}

/* An area that is no memory of the first megabyte: nothing is entered, and nothing has changed. */
static void test_dpmi_no_area(void)
{
    GuestRegs client;
    GuestRegs regs;
    cpu_next_t next = CpuGoOn;

    dpmi_begin();
    regs = dpmi_called(0, DPMI_DATA_SEGMENT);
    regs.es = 0xFFF0;
    host_expect("the switch asks nothing of it",
                dpmi_halt(&dpmi, &vm, &regs, &next) && vm.mode == CpuModeProtected);
    client = regs;
    host_expect("no interrupt gets in", !dpmi_deliver(&dpmi, &vm, &regs, DPMI_VECTOR));
    host_expect("still in protected mode", vm.mode == CpuModeProtected && dpmi.level == NULL);
    host_expect("every register as it was", memcmp(&regs, &client, sizeof(regs)) == 0);
    host_expect("a call ends the program",
                dpmi_interrupt(&dpmi, &vm, DPMI_VECTOR, &regs, &next) && next == CpuStop);
    host_expect("as a fault of the stack", dos.faulted && dos.fault_vector == 12);
}

/* A call that waits is made again: EIP is whole in 32-bit code, and wraps in 16-bit code. */
static void test_dpmi_call_again(void)
{
    GuestRegs regs;

    dpmi_begin();
    regs = dpmi_switched(1);
    regs.eip = 0x00000001U;
    machine_call_again(&vm, &regs, false);
    host_expect_u32("in 16-bit code", regs.eip, 0x0000FFFFU);
    host_expect("a 32-bit code segment",
                dpmi_describe(&vm, regs.cs, 0, 0xFFFFFFFFU, DPMI_CODE, true));
    regs.eip = 0x00450002U;
    machine_call_again(&vm, &regs, false);
    host_expect_u32("on the INT", regs.eip, 0x00450000U);
    regs.eip = 0x00450000U;
    machine_call_again(&vm, &regs, true);
    host_expect_u32("on a stub's HLT", regs.eip, 0x0044FFFFU);
}

#define DPMI_CLOCK_START 10000U
#define DPMI_INTERRUPTED 0x0300U
#define DPMI_MOVED 0x0400U
#define DPMI_ROM_MOUSE 0x0225U
#define DPMI_INVALID 6U
#define DPMI_FAULT_HANDLER 0x0500U

static Machine machine;
static DosMouse mouse;
static uint32_t dpmi_time;
static GuestRegs dpmi_seen;

static uint32_t dpmi_now(void *context)
{
    (void) context;

    return dpmi_time;
}

static uint32_t dpmi_counts(void *context)
{
    (void) context;

    return (uint32_t) ((uint64_t) dpmi_time * 1193182U / 1000U);
}

static void dpmi_wait(void *context, uint32_t until)
{
    (void) context;
    dpmi_time = until;
}

static bool dpmi_port_in(void *context, uint16_t port, uint8_t *value_out)
{
    (void) context;

    return machine_port_in(&machine, port, value_out);
}

static bool dpmi_port_out(void *context, uint16_t port, uint8_t value)
{
    (void) context;

    return machine_port_out(&machine, port, value);
}

static const MachineClock dpmi_clock = {.now = dpmi_now, .wait = dpmi_wait, .counts = dpmi_counts};
static const DosOs dpmi_machine_os = {.port_in = dpmi_port_in, .port_out = dpmi_port_out};

/* The registers as the interrupted code had them, the run's own flag aside. */
static void dpmi_unchanged(const Vm *guest, const GuestRegs *regs, uint32_t eip)
{
    GuestRegs now = *regs;

    now.eflags &= ~(uint32_t) CPU_FLAG_WINDOW;
    dpmi_seen.eflags &= ~(uint32_t) CPU_FLAG_WINDOW;
    dpmi_seen.eip = eip;
    host_expect("in protected mode again", guest->mode == CpuModeProtected);
    host_expect("the client as it was", memcmp(&now, &dpmi_seen, sizeof(now)) == 0);
}

static void dpmi_step_switch(Vm *guest, GuestRegs *regs)
{
    (void) guest;
    *regs = dpmi_called(1, DPMI_DATA_SEGMENT);
}

/* The client runs with its interrupts off until the tick is due, and past it. */
static void dpmi_step_masked(Vm *guest, GuestRegs *regs)
{
    host_expect("in protected mode", guest->mode == CpuModeProtected);
    dpmi_time += 55U;
    regs->eax = 0xC1C2C3C4U;
    regs->eflags &= ~(uint32_t) CPU_FLAG_INTERRUPT;
}

static void dpmi_step_unmasked(Vm *guest, GuestRegs *regs)
{
    host_expect("held while they are off", guest->mode == CpuModeProtected);
    regs->eflags |= CPU_FLAG_INTERRUPT;
    dpmi_seen = *regs;
}

/* Real mode's tick handler, up to its HLT; then its OUT of 20h to the controller. */
static void dpmi_step_tick(Vm *guest, GuestRegs *regs)
{
    host_expect("in real mode", guest->mode == CpuModeReal);
    host_expect_u32("at INT 08h's handler", regs->eip, MACHINE_ROM_START);
    host_expect_u32("the ROM's", regs->cs, MACHINE_ROM_SEGMENT);
}

static void dpmi_step_ends_tick(Vm *guest, GuestRegs *regs)
{
    (void) guest;
    regs->eax = 0x20;
}

/* A handler's IRET. */
static void dpmi_step_back(Vm *guest, GuestRegs *regs)
{
    host_expect("in real mode still", guest->mode == CpuModeReal);
    regs->cs = DOS_STUB_SEGMENT;
    regs->ss = DPMI_AREA_SEGMENT;
    regs->esp = DPMI_REAL_SP;
}

static void dpmi_step_moves(Vm *guest, GuestRegs *regs)
{
    dpmi_unchanged(guest, regs, DPMI_INTERRUPTED);
    dpmi_seen = *regs;
    mouse_record(&mouse, 12, 5, MOUSE_LEFT);
}

static void dpmi_step_mouse(Vm *guest, GuestRegs *regs)
{
    host_expect_u32("the ROM", regs->cs, MACHINE_ROM_SEGMENT);
    host_expect_u32("its way to the mouse's handler", regs->eip, DPMI_ROM_MOUSE);
    dpmi_step_back(guest, regs);
}

static void dpmi_step_faults(Vm *guest, GuestRegs *regs)
{
    dpmi_unchanged(guest, regs, DPMI_MOVED);
    dpmi.client->faults[DPMI_INVALID].selector = regs->cs;
    dpmi.client->faults[DPMI_INVALID].offset = DPMI_FAULT_HANDLER;
}

static void dpmi_step_handler(Vm *guest, GuestRegs *regs)
{
    (void) guest;
    host_expect_u32("the client's own handler", regs->eip, DPMI_FAULT_HANDLER);
}

/*
 * The host behind the machine: the timer's interrupt and the mouse's call
 * find a client in protected mode, wait while its interrupts are off, and
 * leave it as it was; a fault there is the client's first.
 */
static void test_dpmi_machine(void)
{
    static const VmhostFakeStep steps[] = {
        {CpuStepHalt, {0, 0, 0}, DPMI_AT_ENTRY + 1U, dpmi_step_switch},
        {CpuStepStopped, {CPU_STOPPED_DEADLINE, 0, 0}, 0x0200, dpmi_step_masked},
        {CpuStepStopped, {CPU_STOPPED_DEADLINE, 0, 0}, DPMI_INTERRUPTED, dpmi_step_unmasked},
        {CpuStepHalt, {0, 0, 0}, 0x0202, dpmi_step_tick},
        {CpuStepPort, {13, 0, 0x20}, 0x0207, dpmi_step_ends_tick},
        {CpuStepHalt, {0, 0, 0}, DPMI_AT_RETURN + 1U, dpmi_step_back},
        {CpuStepStopped, {CPU_STOPPED_DEADLINE, 0, 0}, DPMI_MOVED, dpmi_step_moves},
        {CpuStepHalt, {0, 0, 0}, DPMI_AT_RETURN + 1U, dpmi_step_mouse},
        {CpuStepFault, {DPMI_INVALID, 0, 0}, DPMI_MOVED, dpmi_step_faults},
        {CpuStepFault, {DPMI_INVALID + 2U, 0, 0}, DPMI_FAULT_HANDLER, dpmi_step_handler},
    };
    GuestRegs regs;

    dpmi_begin();
    vmhost_fake_start(&vm, &fake, steps, sizeof(steps) / sizeof(steps[0]));
    vm.low = true;
    host_expect("the host's code", dpmi_lay(&vm));
    dos_start(&vm, &dos, &dpmi_machine_os, NULL, DPMI_PSP);
    memset(&regs, 0, sizeof(regs));
    dpmi_time = DPMI_CLOCK_START;
    host_expect("the BIOS", bios_start(&vm));
    host_expect("the machine", machine_start(&machine, &vm, &regs, &dpmi_clock, 1000));
    mouse_start(&mouse, &vm);
    regs.eax = 0x000C;
    regs.ecx = 0x001F;
    regs.es = DPMI_HANDLER_SEGMENT;
    host_expect("the mouse's handler", mouse_call(&mouse, &vm, &regs, MACHINE_ROM_MOUSE_HANDLER));
    machine.mouse = &mouse;
    machine.dpmi = &dpmi;
    host_expect("ended by the fault", cpu_run(&vm, &regs));
    host_expect_u32("every step taken", fake.taken, sizeof(steps) / sizeof(steps[0]));
    host_expect("one with no handler", dos.faulted && dos.fault_vector == DPMI_INVALID + 2U);
}

/* INT 23h's stub in real mode goes on to the handler the vector had before every switch. */
static void test_dpmi_break(void)
{
    GuestRegs regs;
    cpu_next_t next;

    dpmi_begin();
    (void) dpmi_switched(0);
    vm.mode = CpuModeReal;
    (void) dpmi_switched(1);
    vm.mode = CpuModeReal;
    memset(&regs, 0, sizeof(regs));
    regs.cs = DOS_STUB_SEGMENT;
    regs.eip = DPMI_AT_REAL_BREAK + 1U;
    host_expect("the host's stub", dpmi_halt(&dpmi, &vm, &regs, &next));
    host_expect_u32("the old handler's segment", regs.cs, 0x2000);
    host_expect_u32("the old handler", regs.eip, 0x3456);
    regs.cs = DOS_STUB_SEGMENT;
    regs.eip = DPMI_AT_REAL_CRITICAL + 1U;
    host_expect("the other", dpmi_halt(&dpmi, &vm, &regs, &next));
    host_expect_u32("its own handler", regs.eip, 0x3478);
    regs.cs = DOS_STUB_SEGMENT;
    regs.eip = 0x0225;
    host_expect("the machine's code is not the host's", !dpmi_halt(&dpmi, &vm, &regs, &next));
}

/* INT 21h where it stands, with the client's own transfer area, and real mode's kept. */
static void test_dpmi_dos(void)
{
    GuestRegs regs;
    cpu_next_t next = CpuStop;
    uint16_t word = 0;

    dpmi_begin();
    regs = dpmi_switched(1);
    regs.eax = 0x99992F00U;
    host_expect("served", dpmi_interrupt(&dpmi, &vm, 0x21, &regs, &next) && next == CpuGoOn);
    host_expect("still in protected mode", vm.mode == CpuModeProtected);
    host_expect_u32("by DOS", dpmi_dos_calls, 1);
    host_expect_u32("the PSP's selector for its area", dpmi_dos_area, 0x0097);
    host_expect_u32("real mode's area as it was", dos.dta_segment, DPMI_PSP);
    host_expect_u32("its offset too", dos.dta_offset, 0x80);
    host_expect("again", dpmi_interrupt(&dpmi, &vm, 0x21, &regs, &next));
    host_expect_u32("the area the client chose", dpmi_dos_area, 0x0107);
    host_expect_u32("a whole offset", dpmi.client->dta.offset, 0x00012345U);
    regs.eax = 0x99996200U;
    regs.ebx = 0x88887777U;
    host_expect("62h", dpmi_interrupt(&dpmi, &vm, 0x21, &regs, &next));
    host_expect_u32("the PSP by its selector", regs.ebx, 0x88880097U);
    host_expect_u32("DOS not asked", dpmi_dos_calls, 2);
    host_expect("the PSP's stack", cpu_low_read16(&vm, DPMI_PSP, 0x2E, &word));
    host_expect_u32("below the area's top", word, DPMI_REAL_SP - 24U);
    host_expect("its segment", cpu_low_read16(&vm, DPMI_PSP, 0x30, &word));
    host_expect_u32("the area", word, DPMI_AREA_SEGMENT);
}

/* A client inside another: each has its own width, and the inner's end leaves the outer whole. */
static void test_dpmi_inside(void)
{
    GuestRegs outer;
    GuestRegs regs;
    uint32_t held;
    uint32_t taken;
    cpu_next_t next;

    dpmi_begin();
    outer = dpmi_switched(1);
    held = dpmi_held;
    taken = dpmi_selectors_taken();
    /* In real mode, as EXEC starts a program: here one with the same memory and a PSP of its own.
     */
    vm.mode = CpuModeReal;
    dos.psp = 0x0800;
    host_expect("its environment", cpu_low_write16(&vm, 0x0800, 0x2C, DPMI_ENVIRONMENT));
    regs = dpmi_switched(0);
    host_expect("a 16-bit client now", !vm.wide);
    host_expect("the outer's selectors not given again",
                regs.ds != outer.ds && regs.cs != outer.cs && regs.es != outer.es);
    dpmi_program_ends(&dpmi, &vm, DPMI_PSP);
    host_expect("another program's end is not its", dpmi.client->psp == 0x0800);
    dpmi_program_ends(&dpmi, &vm, 0x0800);
    host_expect("in real mode", vm.mode == CpuModeReal);
    host_expect("the outer's width", vm.wide);
    host_expect_u32("the outer's selectors", dpmi_selectors_taken(), taken);
    host_expect_u32("the outer's memory", dpmi_held, held);
    host_expect_u32("^C's vector still the host's", dpmi_vector(DPMI_BREAK), 0xF0000308U);
    dpmi_segment("the outer's data", outer.ds, 0x2000FFFFU, 0x0040F201U);
    host_expect("real mode's interrupts its own", !dpmi_deliver(&dpmi, &vm, &regs, DPMI_VECTOR));
    dpmi_program_ends(&dpmi, &vm, DPMI_PSP);
    host_expect("no client", dpmi.client == NULL && !vm.wide);
    host_expect_u32("the vector as it was at first", dpmi_vector(DPMI_BREAK), DPMI_OLD_BREAK);
    host_expect("nothing to do for none", !dpmi_interrupt(&dpmi, &vm, 0x21, &regs, &next));
}

/* The end in the middle of a call: all of it given back, but a vector the program changed. */
static void test_dpmi_end(void)
{
    GuestRegs regs;
    uint16_t selector;
    cpu_next_t next;

    dpmi_begin();
    regs = dpmi_switched(0);
    host_expect("a segment's selector", dpmi_segment_selector(&dpmi, &vm, 0xB800, &selector));
    host_expect("others", dpmi_selectors_take(&dpmi, &vm, 700, &selector));
    host_expect("a call", dpmi_interrupt(&dpmi, &vm, DPMI_VECTOR, &regs, &next));
    dpmi_set_vector(DPMI_CRITICAL, 0x40000001U);
    dpmi_program_ends(&dpmi, &vm, DPMI_PSP);
    host_expect("in real mode", vm.mode == CpuModeReal && dpmi.level == NULL);
    host_expect_u32("no selector taken", dpmi_selectors_taken(), 0);
    host_expect_u32("the handlers' stack given back", fake.released, 1);
    host_expect_u32("the table and the level alone kept", dpmi_held, 2);
    host_expect_u32("the environment by paragraph", dpmi_psp_environment(), DPMI_ENVIRONMENT);
    host_expect_u32("^C's vector back", dpmi_vector(DPMI_BREAK), DPMI_OLD_BREAK);
    host_expect_u32("the program's own left", dpmi_vector(DPMI_CRITICAL), 0x40000001U);
}

static GuestRegs dpmi_31h(uint32_t function, uint32_t ebx, uint32_t ecx, bool good)
{
    GuestRegs regs;
    cpu_next_t next = CpuStop;

    memset(&regs, 0, sizeof(regs));
    regs.eax = function;
    regs.ebx = ebx;
    regs.ecx = ecx;
    regs.eflags = good ? CPU_FLAG_CARRY : 0;
    host_expect("INT 31h the host's",
                dpmi_interrupt(&dpmi, &vm, 0x31, &regs, &next) && next == CpuGoOn);
    host_expect_u32("the carry says", regs.eflags & CPU_FLAG_CARRY, good ? 0U : CPU_FLAG_CARRY);

    return regs;
}

/*
 * The table covers one page at first, whose last selector is the host's own: a
 * run of many goes past it, and a selector past the page is no one's until the
 * table has grown.
 */
static void test_dpmi_table(void)
{
    dpmi_begin();
    (void) dpmi_switched(0);
    host_expect_u32("the host's own", dpmi.client->rom_selector, CPU_SELECTOR(511));
    (void) dpmi_31h(0x0001, CPU_SELECTOR(511), 0, false);
    (void) dpmi_31h(0x0001, CPU_SELECTOR(510), 0, true);
    (void) dpmi_31h(0x0001, CPU_SELECTOR(510) & 0xFFF8U, 0, false);
    (void) dpmi_31h(0x0001, CPU_SELECTOR(512), 0, false);
    host_expect_u32("a run past the page", dpmi_31h(0x0000, 0, 1000, true).eax, CPU_SELECTOR(512));
    (void) dpmi_31h(0x0001, CPU_SELECTOR(1535), 0, true);
    (void) dpmi_31h(0x0001, CPU_SELECTOR(1536), 0, false);
    host_expect_u32("too many", dpmi_31h(0x0000, 0, 8000, false).eax, 0);
    host_expect_u32("the rest", dpmi_31h(0x0000, 0, CPU_SELECTORS - 1512U, true).eax,
                    CPU_SELECTOR(1512));
    /* What is left before the host's own, but the room 000Dh keeps for itself. */
    host_expect_u32("and the first page's", dpmi_31h(0x0000, 0, 511U - 21U, true).eax, 0x00AF);
    host_expect_u32("none left", dpmi_31h(0x0000, 0, 1, false).eax, 0);
    host_expect_u32("not even for a segment", dpmi_31h(0x0002, 0xB800, 0, false).eax, 0x0002);
    (void) dpmi_31h(0x0001, CPU_SELECTOR(4000), 0, true);
    host_expect_u32("the one given back", dpmi_31h(0x0002, 0xB800, 0, true).eax,
                    CPU_SELECTOR(4000));
    host_expect_u32("0002h's stays", dpmi_31h(0x0001, CPU_SELECTOR(4000), 0, true).eax, 0x0001);
    host_expect_u32("and is given again", dpmi_31h(0x0002, 0xB800, 0, true).eax,
                    CPU_SELECTOR(4000));
}

/* What the host needs for a call and cannot have. */
static void test_dpmi_nothing_left(void)
{
    static const uint8_t descriptor[8] = {0xFF, 0x0F, 0x00, 0x00, 0x02, 0xF2, 0x00, 0x00};
    GuestRegs regs;
    GuestRegs named;
    cpu_next_t next = CpuGoOn;

    dpmi_begin();
    regs = dpmi_switched(0);
    dpmi_take_fails = dpmi_takes + 1U;
    (void) dpmi_31h(0x0002, 0xB800, 0, false);
    fake.refuse_sets = true;
    (void) dpmi_31h(0x0002, 0xB800, 0, false);
    (void) dpmi_31h(0x0000, 0, 3, false);
    (void) dpmi_31h(0x000A, regs.ds, 0, false);
    (void) dpmi_31h(0x0007, regs.ds, 0, false);
    (void) dpmi_31h(0x000D, CPU_SELECTOR(2), 0, false);
    host_expect("a descriptor laid", cpu_write(&vm, regs.ds, 0x40, descriptor, 8));
    named = regs;
    named.eax = 0x000C;
    named.ebx = CPU_SELECTOR(300);
    named.es = regs.ds;
    named.edi = 0x40;
    host_expect("000Ch", dpmi_interrupt(&dpmi, &vm, 0x31, &named, &next));
    host_expect_u32("refused", named.eflags & CPU_FLAG_CARRY, CPU_FLAG_CARRY);
    fake.refuse_sets = false;
    host_expect("neither of the two named is the client's",
                !cpu_selector_taken(&vm, CPU_SELECTOR(2)) &&
                    !cpu_selector_taken(&vm, CPU_SELECTOR(300)));
    named.eax = 0x000C;
    host_expect("000Ch again", dpmi_interrupt(&dpmi, &vm, 0x31, &named, &next));
    host_expect_u32("done", named.eflags & CPU_FLAG_CARRY, 0);
    dpmi_segment("as its bytes say", CPU_SELECTOR(300), 0x00000FFFU, 0x0000F202U);
    host_expect_u32("no selector lost", dpmi_31h(0x0000, 0, 1, true).eax, 0x00AF);
    dpmi_take_fails = dpmi_takes + 1U;
    host_expect("a call", dpmi_interrupt(&dpmi, &vm, DPMI_VECTOR, &regs, &next));
    host_expect("ends the program", next == CpuStop && dos.faulted);
    host_expect_u32("as a fault of the stack", dos.fault_vector, 12);
}

/* The client's memory, read as it reads it. */
static uint32_t dpmi_word(uint16_t selector, uint32_t offset)
{
    uint16_t value = 0;

    host_expect("a word read", cpu_read16(&vm, selector, offset, &value));

    return value;
}

static uint32_t dpmi_long(uint16_t selector, uint32_t offset)
{
    return dpmi_word(selector, offset) | (dpmi_word(selector, offset + 2U) << 16);
}

/* INT @p vector in the client: the host's, and the client goes on. */
static void dpmi_int(uint8_t vector, GuestRegs *regs)
{
    cpu_next_t next = CpuStop;

    host_expect("an INT of the host's",
                dpmi_interrupt(&dpmi, &vm, vector, regs, &next) && next == CpuGoOn);
}

/* The HLT before @p eip in the ROM, reached in either mode. */
static void dpmi_rom(GuestRegs *regs, uint32_t eip)
{
    cpu_next_t next = CpuStop;

    regs->cs = vm.mode == CpuModeReal ? DOS_STUB_SEGMENT : dpmi_stub_selector(&dpmi);
    regs->eip = eip;
    host_expect("the host's code", dpmi_halt(&dpmi, &vm, regs, &next) && next == CpuGoOn);
}

static void dpmi_handle(uint8_t vector, uint16_t selector, uint32_t offset)
{
    GuestRegs regs;

    memset(&regs, 0, sizeof(regs));
    regs.eax = 0x0205;
    regs.ebx = vector;
    regs.ecx = selector;
    regs.edx = offset;
    dpmi_int(0x31, &regs);
    host_expect_u32("a handler taken", regs.eflags & CPU_FLAG_CARRY, 0);
}

/* One table of handlers, by INT 31h and by DOS, each offset as wide as the client. */
static void test_dpmi_handlers(void)
{
    GuestRegs regs;

    dpmi_begin();
    host_expect_u32("no stubs without a client", dpmi_stub_selector(&dpmi), 0);
    (void) dpmi_switched(1);
    host_expect_u32("the stubs' selector", dpmi_stub_selector(&dpmi), 0x0FF7);
    dpmi_segment("their segment as wide as the client", 0x0FF7, 0x0000FFFFU, 0x0040FA0FU);
    memset(&regs, 0, sizeof(regs));
    regs.eax = 0x3560;
    regs.ebx = 0x99999999U;
    dpmi_int(0x21, &regs);
    host_expect_u32("a stub's selector by DOS", regs.es, 0x0FF7);
    host_expect_u32("the stub", regs.ebx, 0x000000C0U);
    regs.eax = 0x2560;
    regs.ds = 0x0107;
    regs.edx = 0x00451234U;
    dpmi_int(0x21, &regs);
    regs = dpmi_31h(0x0204, 0x60, 0x99990000U, true);
    host_expect_u32("DOS's handler by INT 31h", regs.ecx, 0x99990107U);
    host_expect_u32("its whole offset", regs.edx, 0x00451234U);
    host_expect_u32("DOS itself not asked", dpmi_dos_calls, 0);
    dpmi_handle(0x60, 0x0FF7, 0xC2);
    host_expect("another's stub is a handler", dpmi_handled(dpmi.client, 0x60));
    dpmi_handle(0x60, 0x0107, 0xC0);
    host_expect("so is its place in another segment", dpmi_handled(dpmi.client, 0x60));
    dpmi_handle(0x60, 0x0FF7, 0xC0);
    host_expect("its own is none", !dpmi_handled(dpmi.client, 0x60));
    host_expect("nor are the next vectors touched",
                !dpmi_handled(dpmi.client, 0x5F) && !dpmi_handled(dpmi.client, 0x61));

    dpmi_begin();
    (void) dpmi_switched(0);
    dpmi_segment("a 16-bit client's stubs", 0x0FFF, 0x0000FFFFU, 0x0000FA0FU);
    dpmi_handle(0x60, 0x0107, 0x99991234U);
    host_expect_u32("a 16-bit offset", dpmi.client->handlers[0x60].offset, 0x1234);
    memset(&regs, 0, sizeof(regs));
    regs.eax = 0x0204;
    regs.ebx = 0x60;
    regs.edx = 0x88888888U;
    dpmi_int(0x31, &regs);
    host_expect_u32("answered in DX alone", regs.edx, 0x88881234U);
    memset(&regs, 0, sizeof(regs));
    regs.eax = 0x3560;
    regs.ebx = 0x99999999U;
    dpmi_int(0x21, &regs);
    host_expect_u32("in BX alone", regs.ebx, 0x99991234U);
}

/* An INT to the client's own handler: its frame on the client's stack, and the virtual flag. */
static void test_dpmi_software(void)
{
    static const struct
    {
        uint8_t vector;
        uint32_t flag;
    } kept[] = {{0x00, 0}, {0x0F, 0}, {0x10, CPU_FLAG_INTERRUPT}, {0x6F, CPU_FLAG_INTERRUPT},
                {0x70, 0}, {0x77, 0}, {0x78, CPU_FLAG_INTERRUPT}, {0xFF, CPU_FLAG_INTERRUPT}};
    GuestRegs client;
    GuestRegs regs;
    cpu_next_t next = CpuGoOn;

    dpmi_begin();
    client = dpmi_switched(0);
    client.eflags = 0x00000247U;
    for (uint32_t at = 0; at < sizeof(kept) / sizeof(kept[0]); at++) {
        dpmi_handle(kept[at].vector, client.cs, 0x4321);
        regs = client;
        dpmi_int(kept[at].vector, &regs);
        host_expect("still in protected mode", vm.mode == CpuModeProtected);
        host_expect_u32("at the handler", regs.eip, 0x4321);
        host_expect_u32("the flag as Windows 95 leaves it", regs.eflags & CPU_FLAG_INTERRUPT,
                        kept[at].flag);
        host_expect_u32("on the client's stack", regs.ss, client.ss);
        host_expect_u32("three words down", regs.esp, client.esp - 6U);
        host_expect_u32("the return", dpmi_word(regs.ss, regs.esp), client.eip);
        host_expect_u32("its segment", dpmi_word(regs.ss, regs.esp + 2U), client.cs);
        host_expect_u32("the flags", dpmi_word(regs.ss, regs.esp + 4U), 0x0247);
    }
    regs = client;
    regs.eflags &= ~(uint32_t) CPU_FLAG_INTERRUPT;
    dpmi_int(0x10, &regs);
    host_expect_u32("off stays off", regs.eflags & CPU_FLAG_INTERRUPT, 0);
    host_expect("no level for any", dpmi.level == NULL);
    regs = client;
    regs.ss = 0;
    host_expect("a stack that takes no frame",
                dpmi_interrupt(&dpmi, &vm, 0x10, &regs, &next) && next == CpuStop);
    host_expect("ends the program", dos.faulted && dos.fault_vector == 12);

    dpmi_begin();
    client = dpmi_switched(1);
    client.eip = 0x00451234U;
    dpmi_handle(0x60, client.cs, 0x00674321U);
    regs = client;
    dpmi_int(0x60, &regs);
    host_expect_u32("a 32-bit handler", regs.eip, 0x00674321U);
    host_expect_u32("three doublewords down", regs.esp, client.esp - 12U);
    host_expect_u32("a whole return", dpmi_long(regs.ss, regs.esp), 0x00451234U);
}

/* A handler that goes on to its vector's stub, whose HLT is the host's. */
static void test_dpmi_stub(void)
{
    GuestRegs client;
    GuestRegs regs;
    cpu_next_t next;

    /* Bits no answer touches, the interrupts on: what the caller's INT pushed. */
    dpmi_begin();
    client = dpmi_switched(1);
    client.esp = 0x0700;
    client.eflags = 0x00000046U;
    host_expect("the frame", cpu_write16(&vm, client.ss, 0x0708, 0x7246));
    regs = client;
    dpmi_rom(&regs, DPMI_VECTOR * 2U + 1U);
    host_expect("on to real mode", vm.mode == CpuModeReal && regs.cs == DPMI_HANDLER_SEGMENT);
    host_expect_u32("with the caller's virtual flag", dpmi_word(regs.ss, regs.esp + 4U), 0x0246);
    regs.eax = 0x11112222U;
    regs.eflags = 0x00000083U;
    regs.esp = DPMI_REAL_SP;
    dpmi_rom(&regs, DPMI_AT_RETURN + 1U);
    host_expect_u32("at the stub's IRET", regs.eip, DPMI_VECTOR * 2U + 1U);
    host_expect_u32("the ROM's selector", regs.cs, 0x0FF7);
    host_expect_u32("the answer", regs.eax, 0x11112222U);
    host_expect_u32("its flags where the IRET takes them", dpmi_word(client.ss, 0x0708), 0x7083);

    /* DOS's calls stand where they are, their carry in the frame as well. */
    dpmi_dos_fails = true;
    host_expect("the frame", cpu_write16(&vm, client.ss, 0x0708, 0x0246));
    regs = client;
    dpmi_rom(&regs, 0x43);
    host_expect_u32("DOS asked", dpmi_dos_calls, 1);
    host_expect_u32("its carry", dpmi_word(client.ss, 0x0708), 0x0247);
    host_expect_u32("the virtual flag the caller's", regs.eflags & CPU_FLAG_INTERRUPT,
                    CPU_FLAG_INTERRUPT);

    /* One that waits is made again from the HLT, its answer still to come. */
    dpmi_dos_waits = true;
    host_expect("the frame", cpu_write16(&vm, client.ss, 0x0708, 0x0246));
    regs = client;
    dpmi_rom(&regs, 0x43);
    host_expect_u32("on the HLT", regs.eip, 0x42);
    host_expect_u32("nothing answered", dpmi_word(client.ss, 0x0708), 0x0246);

    /* A 16-bit client's frame is of words. */
    dpmi_begin();
    client = dpmi_switched(0);
    client.esp = 0x99990700U;
    host_expect("the frame", cpu_write16(&vm, client.ss, 0x0704, 0x0246));
    dpmi_dos_fails = true;
    regs = client;
    dpmi_rom(&regs, 0x43);
    host_expect_u32("its third", dpmi_word(client.ss, 0x0704), 0x0247);

    regs = client;
    regs.cs = dpmi_stub_selector(&dpmi);
    regs.eip = 0x44;
    host_expect("an IRET's place is no stub", !dpmi_halt(&dpmi, &vm, &regs, &next));
    regs.eip = DPMI_STUBS_END + 1U;
    host_expect("nor is what follows them", !dpmi_halt(&dpmi, &vm, &regs, &next));
    regs = client;
    regs.eip = 0x43;
    host_expect("nor the client's own HLT", !dpmi_halt(&dpmi, &vm, &regs, &next));
}

/*
 * A handler the host enters runs on the host's stack, the next one further
 * down where the first has gone, and whatever they do, what they came to goes
 * on as it was.
 */
static void test_dpmi_entered(void)
{
    GuestRegs client;
    GuestRegs first;
    GuestRegs regs;

    dpmi_begin();
    client = dpmi_switched(1);
    client.fs = client.es;
    client.gs = client.cs;
    client.eflags = 0x00000247U;
    dpmi_handle(DPMI_VECTOR, client.cs, 0x4321);
    regs = client;
    host_expect("the host's", dpmi_deliver(&dpmi, &vm, &regs, DPMI_VECTOR));
    host_expect("in protected mode", vm.mode == CpuModeProtected);
    host_expect_u32("at the handler", regs.eip, 0x4321);
    host_expect_u32("the host's stack", regs.ss, dpmi.client->stack_selector);
    host_expect_u32("from its top", regs.esp, DPMI_STACK_SIZE - 12U);
    host_expect_u32("back to the ROM", dpmi_long(regs.ss, regs.esp), DPMI_AT_RETURN);
    host_expect_u32("by its selector", dpmi_long(regs.ss, regs.esp + 4U), 0x0FF7);
    host_expect_u32("the flags of the code below", dpmi_long(regs.ss, regs.esp + 8U), 0x0247);
    host_expect_u32("the virtual flag off", regs.eflags & CPU_FLAG_INTERRUPT, 0);
    host_expect("the client's segments", regs.ds == client.ds && regs.es == client.es &&
                                             regs.fs == client.fs && regs.gs == client.gs);
    regs.ss = client.ss;
    regs.esp = 0x0600;
    first = regs;
    host_expect("another over it", dpmi_deliver(&dpmi, &vm, &regs, DPMI_VECTOR));
    host_expect_u32("on the stack it has gone to", regs.ss, client.ss);
    host_expect_u32("below it", regs.esp, 0x0600U - 12U);
    memset(&regs, 0xEE, sizeof(regs));
    regs.ss = client.ss;
    regs.esp = 0x0600;
    dpmi_rom(&regs, DPMI_AT_RETURN + 1U);
    host_expect("the first goes on", memcmp(&regs, &first, sizeof(regs)) == 0);
    regs.ss = dpmi.client->stack_selector;
    regs.esp = DPMI_STACK_SIZE;
    dpmi_rom(&regs, DPMI_AT_RETURN + 1U);
    host_expect("then the client", memcmp(&regs, &client, sizeof(regs)) == 0);
    host_expect("nothing left", dpmi.level == NULL);
}

/*
 * The same while real mode's code runs: the handler has the segments the
 * client had last, and what it calls in real mode goes on down the stack that
 * code has moved to, where nothing of either is under it.
 */
static void test_dpmi_entered_from_real(void)
{
    GuestRegs client;
    GuestRegs real;
    GuestRegs regs;
    cpu_next_t next;

    dpmi_begin();
    client = dpmi_switched(0);
    client.fs = client.es;
    client.gs = client.cs;
    dpmi_handle(0x1B, client.cs, 0x1111);
    regs = client;
    dpmi_int(DPMI_VECTOR, &regs);
    regs.ss = 0x1800;
    regs.esp = 0x0400;
    regs.eip = 0x0077;
    regs.eflags = 0x00023287U;
    real = regs;
    host_expect("a tick with no handler is real mode's own",
                !dpmi_interrupt(&dpmi, &vm, 0x1C, &regs, &next));
    host_expect("as is any other INT", !dpmi_interrupt(&dpmi, &vm, 0x1B, &regs, &next));
    dpmi_handler_set(dpmi.client, 0x1C, (DpmiAddress) {0x4321, client.cs});
    dpmi_int(0x1C, &regs);
    host_expect("in protected mode", vm.mode == CpuModeProtected);
    host_expect_u32("at the tick's handler", regs.eip, 0x4321);
    host_expect_u32("the host's stack", regs.ss, dpmi.client->stack_selector);
    host_expect_u32("from its top", regs.esp, DPMI_STACK_SIZE - 6U);
    host_expect_u32("its flags, no privilege with them", dpmi_word(regs.ss, regs.esp + 4U), 0x0287);
    host_expect_u32("the interrupts on, as they were", regs.eflags, 0x00000287U);
    host_expect("the client's segments", regs.ds == client.ds && regs.es == client.es &&
                                             regs.fs == client.fs && regs.gs == client.gs);

    dpmi_int(DPMI_VECTOR, &regs);
    host_expect("real mode again", vm.mode == CpuModeReal);
    host_expect_u32("on the stack it had", regs.ss, 0x1800);
    host_expect_u32("below it", regs.esp, 0x0400U - 6U);
    regs.esp = 0x0400;
    dpmi_rom(&regs, DPMI_AT_RETURN + 1U);
    regs.ss = dpmi.client->stack_selector;
    regs.esp = 0x99990000U | DPMI_STACK_SIZE;
    dpmi_rom(&regs, DPMI_AT_RETURN + 1U);
    host_expect("real mode's code goes on", vm.mode == CpuModeReal);
    host_expect("as it was", memcmp(&regs, &real, sizeof(regs)) == 0);

    /* With its interrupts off the tick's handler has them off too, and so has a device's. */
    regs.eflags &= ~(uint32_t) CPU_FLAG_INTERRUPT;
    dpmi_int(0x1C, &regs);
    host_expect_u32("off as they were", regs.eflags & CPU_FLAG_INTERRUPT, 0);
    regs.ss = dpmi.client->stack_selector;
    regs.esp = DPMI_STACK_SIZE;
    dpmi_rom(&regs, DPMI_AT_RETURN + 1U);
    regs = real;
    host_expect("a device's", dpmi_deliver(&dpmi, &vm, &regs, 0x1B));
    host_expect_u32("off whatever they were", regs.eflags & CPU_FLAG_INTERRUPT, 0);

    /* The coprocessor's, which the ROM makes for an error, goes to the client's handler too. */
    regs.ss = dpmi.client->stack_selector;
    regs.esp = DPMI_STACK_SIZE;
    dpmi_rom(&regs, DPMI_AT_RETURN + 1U);
    regs = real;
    dpmi_handler_set(dpmi.client, 0x75, (DpmiAddress) {0x4322, client.cs});
    dpmi_int(0x75, &regs);
    host_expect("in protected mode", vm.mode == CpuModeProtected);
    host_expect_u32("at the coprocessor's handler", regs.eip, 0x4322);
}

/* INT 23h's stub in real mode, now that the client has a handler: then on from its IRET. */
static void test_dpmi_break_taken(void)
{
    GuestRegs client;
    GuestRegs regs;

    dpmi_begin();
    client = dpmi_switched(0);
    dpmi_handle(DPMI_CRITICAL, client.cs, 0x4321);
    regs = client;
    dpmi_int(DPMI_VECTOR, &regs);
    dpmi_rom(&regs, DPMI_AT_REAL_BREAK + 1U);
    host_expect_u32("^C has none", regs.eip, 0x3456);
    dpmi_rom(&regs, DPMI_AT_REAL_CRITICAL + 1U);
    host_expect("the critical error's", vm.mode == CpuModeProtected && regs.eip == 0x4321);
    host_expect_u32("on the host's stack", regs.ss, dpmi.client->stack_selector);
    regs.esp = DPMI_STACK_SIZE;
    dpmi_rom(&regs, DPMI_AT_RETURN + 1U);
    host_expect("in real mode", vm.mode == CpuModeReal);
    host_expect_u32("at the stub's IRET", regs.eip, DPMI_AT_REAL_CRITICAL + 1U);
    host_expect_u32("of the ROM", regs.cs, DOS_STUB_SEGMENT);
}

/* The block of a call into real mode, each field with a value of its own. */
static const uint8_t dpmi_block[0x32] = {
    0x64, 0x63, 0x62, 0x61, 0x54, 0x53, 0x52, 0x51, 0x74, 0x73, 0x72, 0x71, 0x94,
    0x93, 0x92, 0x91, 0x24, 0x23, 0x22, 0x21, 0x44, 0x43, 0x42, 0x41, 0x34, 0x33,
    0x32, 0x31, 0x14, 0x13, 0x12, 0x11, 0xD7, 0x0A, 0x66, 0x66, 0x55, 0x55, 0x77,
    0x77, 0x88, 0x88, 0x45, 0x23, 0x00, 0x19, 0x00, 0x00, 0x00, 0x00};

#define DPMI_BLOCK 0x0040U
#define DPMI_PROCEDURE_SEGMENT 0x1900U
#define DPMI_PROCEDURE 0x2345U

/* INT 31h @p function with two words to copy, and the block at ES:EDI. */
static GuestRegs dpmi_calling(const GuestRegs *client, uint32_t function, uint16_t ss, uint16_t sp)
{
    uint8_t block[sizeof(dpmi_block)];
    GuestRegs regs = *client;

    memcpy(block, dpmi_block, sizeof(block));
    block[0x2E] = (uint8_t) sp;
    block[0x2F] = (uint8_t) (sp >> 8);
    block[0x30] = (uint8_t) ss;
    block[0x31] = (uint8_t) (ss >> 8);
    regs.eax = 0x99990000U | function;
    regs.ebx = DPMI_VECTOR;
    regs.ecx = 2;
    regs.es = client->ds;
    regs.edi = DPMI_BLOCK;
    regs.eflags |= CPU_FLAG_CARRY;
    host_expect("the block", cpu_write(&vm, regs.es, DPMI_BLOCK, block, sizeof(block)));
    host_expect("two words", cpu_write16(&vm, regs.ss, regs.esp, 0xA1AA) &&
                                 cpu_write16(&vm, regs.ss, regs.esp + 2U, 0xA2AA));

    return regs;
}

/* Real mode's side of a call, @p at the bytes of its return; then its end, and the block's. */
static void dpmi_called_and_back(const GuestRegs *caller, GuestRegs *regs, uint16_t ss,
                                 uint32_t top, uint32_t at)
{
    static const uint8_t after[0x32] = {0x68, 0x67, 0x66, 0x65, 0x58, 0x57, 0x56, 0x55, 0x78, 0x77,
                                        0x76, 0x75, 0x94, 0x93, 0x92, 0x91, 0xF4, 0xF3, 0xF2, 0xF1,
                                        0xD8, 0xD7, 0xD6, 0xD5, 0xC8, 0xC7, 0xC6, 0xC5, 0xE4, 0xE3,
                                        0xE2, 0xE1, 0xD7, 0x3A, 0x22, 0x22, 0x11, 0x11, 0x33, 0x33,
                                        0x44, 0x44, 0x45, 0x23, 0x00, 0x19, 0x00, 0x00, 0x00, 0x00};
    uint8_t block[sizeof(after)];
    GuestRegs expected = *caller;

    host_expect("in real mode", vm.mode == CpuModeReal);
    host_expect("the general registers", regs->eax == 0x11121314U && regs->ebx == 0x21222324U &&
                                             regs->ecx == 0x31323334U && regs->edx == 0x41424344U);
    host_expect("the others",
                regs->esi == 0x51525354U && regs->edi == 0x61626364U && regs->ebp == 0x71727374U);
    host_expect("the segments", regs->ds == 0x5555 && regs->es == 0x6666 && regs->fs == 0x7777 &&
                                    regs->gs == 0x8888);
    host_expect_u32("the stack's segment", regs->ss, ss);
    host_expect_u32("below the words and the return", regs->esp, top - 4U - at);
    host_expect_u32("which is the ROM's", dpmi_long(ss, regs->esp),
                    (DOS_STUB_SEGMENT << 16) | DPMI_AT_RETURN);
    host_expect_u32("the first word", dpmi_word(ss, regs->esp + at), 0xA1AA);
    host_expect_u32("the second", dpmi_word(ss, regs->esp + at + 2U), 0xA2AA);

    regs->eax = 0xE1E2E3E4U;
    regs->ebx = 0xF1F2F3F4U;
    regs->ecx = 0xC5C6C7C8U;
    regs->edx = 0xD5D6D7D8U;
    regs->esi = 0x55565758U;
    regs->edi = 0x65666768U;
    regs->ebp = 0x75767778U;
    regs->ds = 0x1111;
    regs->es = 0x2222;
    regs->fs = 0x3333;
    regs->gs = 0x4444;
    regs->eflags = 0x00020AD5U;
    regs->esp += at;
    dpmi_rom(regs, DPMI_AT_RETURN + 1U);
    expected.eflags &= ~(uint32_t) CPU_FLAG_CARRY;
    host_expect("in protected mode", vm.mode == CpuModeProtected);
    host_expect("the caller as it was, the carry clear",
                memcmp(regs, &expected, sizeof(expected)) == 0);
    host_expect("the block", cpu_read(&vm, regs->es, DPMI_BLOCK, block, sizeof(block)));
    block[0x2E] = block[0x2F] = block[0x30] = block[0x31] = 0;
    host_expect("the answers in it, its addresses as they were",
                memcmp(block, after, sizeof(block)) == 0);
}

/* Calls into real mode: 0300h by a vector, 0301h a far procedure, 0302h with an IRET's frame. */
static void test_dpmi_real_calls(void)
{
    static const struct
    {
        uint32_t function;
        uint16_t segment;
        uint16_t offset;
        uint32_t frame;
        uint32_t flags;
    } calls[] = {{0x0300, DPMI_HANDLER_SEGMENT, DPMI_HANDLER_OFFSET, 6, 0x08D7},
                 {0x0301, DPMI_PROCEDURE_SEGMENT, DPMI_PROCEDURE, 4, 0x0AD7},
                 {0x0302, DPMI_PROCEDURE_SEGMENT, DPMI_PROCEDURE, 6, 0x08D7}};
    GuestRegs client;
    GuestRegs caller;
    GuestRegs regs;

    dpmi_begin();
    client = dpmi_switched(1);
    for (uint32_t at = 0; at < sizeof(calls) / sizeof(calls[0]); at++) {
        caller = dpmi_calling(&client, calls[at].function, 0, 0);
        regs = caller;
        dpmi_int(0x31, &regs);
        host_expect_u32("the segment called", regs.cs, calls[at].segment);
        host_expect_u32("the code called", regs.eip, calls[at].offset);
        host_expect_u32("its flags", regs.eflags, calls[at].flags);
        if (calls[at].frame == 6U) {
            host_expect_u32("the block's in its frame", dpmi_word(regs.ss, regs.esp + 4U), 0x0AD7);
        }
        dpmi_called_and_back(&caller, &regs, DPMI_AREA_SEGMENT, DPMI_REAL_SP, calls[at].frame);
    }

    /* A stack named by either half is the caller's own. */
    caller = dpmi_calling(&client, 0x0301, 0x1500, 0);
    regs = caller;
    dpmi_int(0x31, &regs);
    dpmi_called_and_back(&caller, &regs, 0x1500, 0x10000U, 4);
    caller = dpmi_calling(&client, 0x0301, 0, 0x0700);
    regs = caller;
    dpmi_int(0x31, &regs);
    dpmi_called_and_back(&caller, &regs, 0, 0x0700, 4);
}

/* An interrupt nobody serves is said, whether the client's INT comes to it or its 0300h. */
static void test_dpmi_unserved(void)
{
    static const uint32_t unused = ((uint32_t) DOS_STUB_SEGMENT << 16) | DOS_UNUSED_HANDLER;
    GuestRegs client;
    GuestRegs regs;

    dpmi_begin();
    dpmi_set_vector(0x7A, unused);
    dpmi_set_vector(0x7B, unused);
    client = dpmi_switched(1);
    regs = client;
    dpmi_int(0x7A, &regs);
    host_expect_u32("real mode's IRET", (regs.cs << 16) | regs.eip, unused);
    host_expect_u32("said", dpmi_says, 1);
    host_expect_string("by its number", dpmi_said, "DOS!INT7A");
    regs.esp = DPMI_REAL_SP;
    dpmi_rom(&regs, DPMI_AT_RETURN + 1U);
    regs = dpmi_calling(&client, 0x0300, 0, 0);
    regs.ebx = 0x7B;
    dpmi_int(0x31, &regs);
    host_expect_u32("the same IRET", (regs.cs << 16) | regs.eip, unused);
    host_expect_string("said too", dpmi_said, "DOS!INT7B");
    regs.esp = DPMI_REAL_SP;
    dpmi_rom(&regs, DPMI_AT_RETURN + 1U);
    regs = client;
    dpmi_int(DPMI_VECTOR, &regs);
    host_expect_u32("nothing of one with a handler", dpmi_says, 2);
}

/* Calls that cannot be made: the carry, AX as it was, and the client where it was. */
static void test_dpmi_real_calls_refused(void)
{
    GuestRegs client;
    GuestRegs caller;
    GuestRegs regs;

    dpmi_begin();
    client = dpmi_switched(0);
    for (uint32_t at = 0; at < 4U; at++) {
        caller = dpmi_calling(&client, 0x0301, at == 2U ? 0xFFFF : 0x1500, 0);
        caller.eflags &= ~(uint32_t) CPU_FLAG_CARRY;
        if (at == 0) {
            caller.es = 0;
        } else if (at == 1U) {
            caller.ss = 0;
        } else if (at == 3U) {
            dpmi_take_fails = dpmi_takes + 1U;
        }
        regs = caller;
        dpmi_int(0x31, &regs);
        host_expect("in protected mode", vm.mode == CpuModeProtected && dpmi.level == NULL);
        host_expect_u32("the carry set", regs.eflags, caller.eflags | CPU_FLAG_CARRY);
        regs.eflags = caller.eflags;
        host_expect("nothing else", memcmp(&regs, &caller, sizeof(regs)) == 0);
    }
}

/* What there is to know of the host, and what Windows 95's refuses too: nothing is said of that. */
static void test_dpmi_information(void)
{
    static const uint16_t unknown[] = {0x0206, 0x0307, 0x0401, 0x0903, 0x0A00, 0x0B04, 0x0C00,
                                       0x0C01, 0x0D00, 0x0E02, 0x0F00, 0x1000, 0xFFFF};
    GuestRegs client;
    GuestRegs regs;

    dpmi_begin();
    client = dpmi_switched(0);
    regs = client;
    regs.eax = 0x11110400U;
    regs.ebx = 0x22222222U;
    regs.ecx = 0x33333333U;
    regs.edx = 0x44444444U;
    regs.eflags |= CPU_FLAG_CARRY;
    dpmi_int(0x31, &regs);
    host_expect_u32("0400h: its version", regs.eax, 0x1111005AU);
    host_expect_u32("0400h: what it can", regs.ebx, 0x2222000DU);
    host_expect_u32("0400h: the processor", regs.ecx, 0x33333304U);
    host_expect_u32("0400h: the controllers", regs.edx, 0x44440870U);
    host_expect_u32("0400h: done", regs.eflags & CPU_FLAG_CARRY, 0);

    regs = dpmi_31h(0x0E00, 0, 0, true);
    host_expect_u32("0E00h: a coprocessor", regs.eax & 0xFFFFU, 0x0034);
    (void) dpmi_31h(0x0E01, 0xFFFD, 0, true);
    regs = dpmi_31h(0x0E00, 0, 0, true);
    host_expect_u32("0E01h: enabled", regs.eax & 0xFFFFU, 0x0035);
    host_expect_u32("nothing said so far", dpmi_says, 0);
    (void) dpmi_31h(0x0E01, 0x0002, 0, false);
    host_expect("0E01h: to be emulated, not built", strcmp(dpmi_said, "DOS!INT31.0E01") == 0);
    regs = dpmi_31h(0x0E00, 0, 0, true);
    host_expect_u32("0E01h: refused, nothing changed", regs.eax & 0xFFFFU, 0x0035);
    (void) dpmi_31h(0x0E01, 0, 0, true);
    regs = dpmi_31h(0x0E00, 0, 0, true);
    host_expect_u32("0E01h: not enabled", regs.eax & 0xFFFFU, 0x0034);
    host_expect_u32("said once", dpmi_says, 1);

    for (uint32_t at = 0; at < sizeof(unknown) / sizeof(unknown[0]); at++) {
        regs = dpmi_31h(unknown[at], 0, 0, false);
        host_expect_u32("AX as it came", regs.eax & 0xFFFFU, unknown[at]);
    }
    host_expect_u32("what does not exist is not said", dpmi_says, 1);
    for (uint16_t function = 0x0B00; function <= 0x0B03; function++) {
        (void) dpmi_31h(function, 0, 0, false);
        (void) dpmi_31h(function, 0, 0, false);
    }
    host_expect_u32("what is not built is, each once", dpmi_says, 5);
    host_expect("by its number", strcmp(dpmi_said, "DOS!INT31.0B03") == 0);
}

void test_vmhost_dpmi(void)
{
    test_dpmi_code();
    test_dpmi_found();
    test_dpmi_switch();
    test_dpmi_switch_apart();
    test_dpmi_switch_refused();
    test_dpmi_reflection();
    test_dpmi_delivery();
    test_dpmi_returns();
    test_dpmi_no_area();
    test_dpmi_call_again();
    test_dpmi_machine();
    test_dpmi_break();
    test_dpmi_dos();
    test_dpmi_inside();
    test_dpmi_end();
    test_dpmi_table();
    test_dpmi_nothing_left();
    test_dpmi_handlers();
    test_dpmi_software();
    test_dpmi_stub();
    test_dpmi_entered();
    test_dpmi_entered_from_real();
    test_dpmi_break_taken();
    test_dpmi_real_calls();
    test_dpmi_unserved();
    test_dpmi_real_calls_refused();
    test_dpmi_information();
    free(vm.segments);
    vm.segments = NULL;
}
