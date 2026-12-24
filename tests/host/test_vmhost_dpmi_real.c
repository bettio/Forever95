/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The ways from real mode into a DPMI client and between the modes (ADR-341)
 * on the fake backend: callbacks, 0305h's routine and the raw switch. What a
 * client sees of them is held by D3REAL's own run (run.dpmi_real16 and
 * run.dpmi_real32); here is what that leaves out: every register of the block
 * both ways, a callback inside another, one that a child's code calls, what a
 * handler finds after a raw switch, and whatever cannot be done.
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

#define REAL_PSP 0x1000U
#define REAL_DATA 0x1200U
#define REAL_AREA 0x1400U
#define REAL_SP 0x0800U
/* A program the client runs, a client in its turn, and where its code calls back from. */
#define CHILD_PSP 0x0800U
#define CHILD_AREA 0x1600U
#define CALLER_STACK 0x1800U
#define CALLER_SP 0x0400U
#define REAL_VECTOR 0x66U
#define REAL_HANDLER 0x30000066U
/* In the client's data: a callback's block, another, and what 0305h's routine writes. */
#define BLOCK_AT 0x0040U
#define BLOCK_SIZE 0x32U
#define OTHER_AT 0x0140U
#define STATE_AT 0x0200U
#define STATE_SIZE 36U
#define PROCEDURE 0x4321U
/* As many callbacks as an offset goes, 16 bytes apart. */
#define CALLBACKS 4048U

static Vm vm;
static VmhostFake fake;
static Dos dos;
static DosMemory chain;
static Dpmi dpmi;
static uint32_t real_held;
static uint32_t real_takes;
/* Which of the host's requests for its own memory finds none, counted from 1. */
static uint32_t real_take_fails;
/* The client at its switch. */
static GuestRegs client;

static void *real_take(void *context, uint32_t size)
{
    (void) context;
    if (++real_takes == real_take_fails) {
        return NULL;
    }
    real_held++;

    return calloc(1, size);
}

static void real_give(void *context, void *memory)
{
    (void) context;
    real_held--;
    free(memory);
}

static const DpmiOs real_os = {real_take, real_give, NULL};
static const DosOs real_dos_os = {0};
static const DpmiAmounts real_amounts = {0, DPMI_NO_LIMIT};

/* The program at @p psp makes its switch, with @p area for real mode's stack. */
static GuestRegs real_switched(uint16_t psp, uint16_t area, bool wide)
{
    GuestRegs regs;
    cpu_next_t next;

    memset(&regs, 0, sizeof(regs));
    dos.psp = psp;
    vm.mode = CpuModeReal;
    regs.eax = wide ? 1U : 0U;
    regs.esp = REAL_SP;
    regs.eip = DPMI_AT_ENTRY + 1U;
    regs.cs = DOS_STUB_SEGMENT;
    regs.ds = REAL_DATA;
    regs.ss = REAL_DATA;
    regs.es = area;
    regs.eflags = 0x0202;
    host_expect("a client", dpmi_halt(&dpmi, &vm, &regs, &next) && vm.mode == CpuModeProtected);
    regs.eip = 0x0100;
    regs.ebp = 0xB0B1B2B3U;

    return regs;
}

static void real_begin(bool wide)
{
    free(vm.segments);
    vmhost_fake_start(&vm, &fake, NULL, 0);
    vm.low = true;
    real_held = 0;
    real_takes = 0;
    real_take_fails = 0;
    dos_start(&vm, &dos, &real_dos_os, NULL, REAL_PSP);
    dpmi_start(&dpmi, &real_os, NULL, &dos, &chain, &real_amounts);
    host_expect("the host's code laid", dpmi_lay(&vm));
    dpmi_set_real_vector(&vm, REAL_VECTOR, REAL_HANDLER);
    client = real_switched(REAL_PSP, REAL_AREA, wide);
}

static uint32_t real_selectors(void)
{
    uint32_t count = 0;

    for (uint32_t index = 0; index < CPU_SELECTORS; index++) {
        count += cpu_selector_taken(&vm, CPU_SELECTOR(index)) ? 1U : 0U;
    }

    return count;
}

/* INT REAL_VECTOR in protected mode: real mode's handler, on the stack that @p regs then have. */
static void real_int(GuestRegs *regs)
{
    cpu_next_t next = CpuStop;

    host_expect("an INT of the host's",
                dpmi_interrupt(&dpmi, &vm, REAL_VECTOR, regs, &next) && next == CpuGoOn);
    host_expect("in real mode", vm.mode == CpuModeReal);
}

/* INT 31h in the running client, @p good or refused, and nothing said not built. */
static void real_31h(GuestRegs *regs, bool good)
{
    cpu_next_t next = CpuStop;

    regs->eflags = good ? regs->eflags | CPU_FLAG_CARRY : regs->eflags & ~(uint32_t) CPU_FLAG_CARRY;
    host_expect("INT 31h the host's",
                dpmi_interrupt(&dpmi, &vm, 0x31, regs, &next) && next == CpuGoOn);
    host_expect_u32("the carry says", regs->eflags & CPU_FLAG_CARRY, good ? 0U : CPU_FLAG_CARRY);
}

/* The HLT before @p eip in the ROM, reached in either mode. */
static void real_rom(GuestRegs *regs, uint32_t eip)
{
    cpu_next_t next = CpuStop;

    regs->cs = vm.mode == CpuModeReal ? DOS_STUB_SEGMENT : dpmi_stub_selector(&dpmi);
    regs->eip = eip;
    host_expect("the host's code", dpmi_halt(&dpmi, &vm, regs, &next) && next == CpuGoOn);
}

/* 0303h for the running client's PROCEDURE, the block at BLOCK_AT of @p regs's data. */
static GuestRegs callback_asked(const GuestRegs *regs, bool good)
{
    GuestRegs asked = *regs;

    asked.eax = 0x99990303U;
    asked.ecx = 0xC1C2C3C4U;
    asked.edx = 0xD1D2D3D4U;
    asked.ds = regs->cs;
    asked.esi = vm.wide ? 0x00050000U | PROCEDURE : 0x99990000U | PROCEDURE;
    asked.es = regs->ds;
    asked.edi = vm.wide ? BLOCK_AT : 0x77770000U | BLOCK_AT;
    real_31h(&asked, good);

    return asked;
}

/* Real mode's code past the HLT of the callback whose address @p address has in CX:DX. */
static GuestRegs callback_reached(const GuestRegs *address)
{
    GuestRegs regs;

    memset(&regs, 0, sizeof(regs));
    regs.eax = 0x11121314U;
    regs.ebx = 0x21222324U;
    regs.ecx = 0x31323334U;
    regs.edx = 0x41424344U;
    regs.esi = 0x51525354U;
    regs.edi = 0x61626364U;
    regs.ebp = 0x71727374U;
    regs.esp = CALLER_SP;
    regs.eflags = 0x00020AD7U;
    regs.ds = 0x5555;
    regs.es = 0x6666;
    regs.fs = 0x7777;
    regs.gs = 0x8888;
    regs.ss = CALLER_STACK;
    regs.cs = (uint16_t) address->ecx;
    regs.eip = (address->edx & DPMI_WORD) + 1U;

    return regs;
}

static cpu_next_t callback_called(GuestRegs *regs)
{
    cpu_next_t next = CpuStop;

    vm.mode = CpuModeReal;
    host_expect("a callback's address", dpmi_halt(&dpmi, &vm, regs, &next));

    return next;
}

static void callback_fails(const char *what, GuestRegs *address)
{
    GuestRegs regs = callback_reached(address);

    dos.faulted = false;
    host_expect(what, callback_called(&regs) == CpuStop);
    host_expect("the program ends", dos.faulted && dos.fault_vector == 12);
}

/* The procedure's IRET, from where the host entered it. */
static void callback_ends(GuestRegs *regs)
{
    regs->esp += vm.wide ? 12U : 6U;
    real_rom(regs, DPMI_AT_RETURN + 1U);
}

/* The block as callback_reached's code left its registers, at the address @p address has. */
static void block_expect(const GuestRegs *address)
{
    uint8_t expected[BLOCK_SIZE] = {0x64, 0x63, 0x62, 0x61, 0x54, 0x53, 0x52, 0x51, 0x74, 0x73,
                                    0x72, 0x71, 0xEE, 0xEE, 0xEE, 0xEE, 0x24, 0x23, 0x22, 0x21,
                                    0x44, 0x43, 0x42, 0x41, 0x34, 0x33, 0x32, 0x31, 0x14, 0x13,
                                    0x12, 0x11, 0xD7, 0x3A, 0x66, 0x66, 0x55, 0x55, 0x77, 0x77,
                                    0x88, 0x88, 0x00, 0x00, 0x00, 0x00, 0x00, 0x04, 0x00, 0x18};
    uint8_t block[BLOCK_SIZE + 1U];

    expected[0x2A] = (uint8_t) address->edx;
    expected[0x2B] = (uint8_t) (address->edx >> 8);
    expected[0x2C] = (uint8_t) address->ecx;
    expected[0x2D] = (uint8_t) (address->ecx >> 8);
    host_expect("the block read", cpu_read(&vm, client.ds, BLOCK_AT, block, sizeof(block)));
    host_expect("real mode's registers in it, and what is reserved as it was",
                memcmp(block, expected, sizeof(expected)) == 0);
    host_expect_u32("nothing past it", block[BLOCK_SIZE], 0xEE);
}

/* A block the procedure lays elsewhere, each field with a value of its own. */
static void block_answered(void)
{
    static const uint8_t block[BLOCK_SIZE] = {
        0x68, 0x67, 0x66, 0x65, 0x58, 0x57, 0x56, 0x55, 0x78, 0x77, 0x76, 0x75, 0x98,
        0x97, 0x96, 0x95, 0xF4, 0xF3, 0xF2, 0xF1, 0xD8, 0xD7, 0xD6, 0xD5, 0xC8, 0xC7,
        0xC6, 0xC5, 0xE4, 0xE3, 0xE2, 0xE1, 0x85, 0x76, 0x22, 0x22, 0x11, 0x11, 0x33,
        0x33, 0x44, 0x44, 0x89, 0x67, 0x00, 0x1A, 0x80, 0x03, 0x00, 0x1C};

    host_expect("another block", cpu_write(&vm, client.ds, OTHER_AT, block, sizeof(block)));
}

static void test_callback(bool wide)
{
    uint8_t filled[BLOCK_SIZE + 1U];
    CpuDescriptor stack = {0, 0};
    GuestRegs address;
    GuestRegs called;
    GuestRegs regs;
    uint32_t width = wide ? 4U : 2U;
    uint16_t word = 0;

    real_begin(wide);
    address = callback_asked(&client, true);
    host_expect_u32("its segment, CX alone", address.ecx, 0xC1C2F000U);
    host_expect_u32("its offset, DX alone", address.edx, 0xD1D2030EU);
    host_expect_u32("AX as it was", address.eax, 0x99990303U);
    memset(filled, 0xEE, sizeof(filled));
    host_expect("the block filled", cpu_write(&vm, client.ds, BLOCK_AT, filled, sizeof(filled)));

    called = callback_reached(&address);
    regs = called;
    host_expect("it goes on", callback_called(&regs) == CpuGoOn);
    host_expect("in protected mode", vm.mode == CpuModeProtected);
    host_expect_u32("the procedure's code", regs.cs, client.cs);
    host_expect_u32("the procedure", regs.eip, wide ? 0x00050000U | PROCEDURE : PROCEDURE);
    host_expect_u32("the host's stack", regs.ss, dpmi.client->stack_selector);
    host_expect_u32("from its top", regs.esp, DPMI_STACK_SIZE - 3U * width);
    host_expect("the way back", cpu_read16(&vm, regs.ss, regs.esp, &word));
    host_expect_u32("the ROM's", word, DPMI_AT_RETURN);
    host_expect("its segment", cpu_read16(&vm, regs.ss, regs.esp + width, &word));
    host_expect_u32("by the client's selector", word, dpmi.client->rom_selector);
    host_expect("the flags", cpu_read16(&vm, regs.ss, regs.esp + 2U * width, &word));
    host_expect_u32("real mode's", word, 0x0AD7);
    host_expect_u32("the interrupts off", regs.eflags & CPU_FLAG_INTERRUPT, 0);
    host_expect("the block's address as it was given",
                regs.es == client.ds && regs.edi == BLOCK_AT);
    host_expect_u32("real mode's SP", regs.esi, CALLER_SP);
    host_expect("the segment of its stack", cpu_segment_get(&vm, regs.ds, &stack));
    host_expect_u32("64 KB of it", stack.low, 0x8000FFFFU);
    host_expect_u32("data, 16 bits wide", stack.high, 0x0000F201U);
    host_expect("the other registers go through",
                regs.eax == called.eax && regs.ebx == called.ebx && regs.ecx == called.ecx &&
                    regs.edx == called.edx && regs.ebp == called.ebp);
    block_expect(&address);

    /* It answers in a block of its own choosing, whose every field real mode then has. */
    block_answered();
    regs.es = client.ds;
    regs.edi = wide ? OTHER_AT : 0x33330000U | OTHER_AT;
    callback_ends(&regs);
    host_expect("in real mode", vm.mode == CpuModeReal && dpmi.level == NULL);
    host_expect("the general registers", regs.eax == 0xE1E2E3E4U && regs.ebx == 0xF1F2F3F4U &&
                                             regs.ecx == 0xC5C6C7C8U && regs.edx == 0xD5D6D7D8U);
    host_expect("the others",
                regs.esi == 0x55565758U && regs.edi == 0x65666768U && regs.ebp == 0x75767778U);
    host_expect("the segments",
                regs.ds == 0x1111 && regs.es == 0x2222 && regs.fs == 0x3333 && regs.gs == 0x4444);
    host_expect("where it goes on", regs.cs == 0x1A00 && regs.eip == 0x6789);
    host_expect("the stack", regs.ss == 0x1C00 && regs.esp == 0x0380);
    host_expect_u32("the flags, none that is not real mode's", regs.eflags, 0x0687);
}

/* A callback whose procedure has real mode's code run, which calls it again. */
static void test_callback_inside(void)
{
    GuestRegs address;
    GuestRegs first;
    GuestRegs second;
    GuestRegs regs;
    CpuDescriptor stack = {0, 0};
    cpu_next_t next = CpuStop;

    real_begin(true);
    address = callback_asked(&client, true);
    first = callback_reached(&address);
    host_expect("the first", callback_called(&first) == CpuGoOn);
    regs = first;
    host_expect("an INT", dpmi_interrupt(&dpmi, &vm, REAL_VECTOR, &regs, &next));
    host_expect_u32("on the stack of the code that called back", regs.ss, CALLER_STACK);
    host_expect_u32("below it", regs.esp, CALLER_SP - 6U);
    second = callback_reached(&address);
    second.ss = 0x1900;
    host_expect("the second", callback_called(&second) == CpuGoOn);
    host_expect_u32("on the stack of the first", second.ss, first.ss);
    host_expect_u32("below it", second.esp, first.esp - 12U);
    host_expect("its own caller's stack", cpu_segment_get(&vm, second.ds, &stack));
    host_expect_u32("by the callback's selector", stack.low, 0x9000FFFFU);
    callback_ends(&second);
    host_expect("the INT's handler goes on", vm.mode == CpuModeReal && second.ss == 0x1900);
    regs.esp = CALLER_SP;
    real_rom(&regs, DPMI_AT_RETURN + 1U);
    host_expect("then the first",
                vm.mode == CpuModeProtected && regs.esp == first.esp && regs.eip == first.eip);
}

/* 0304h: which addresses it takes, and what is left of one. */
static void test_callback_given_back(void)
{
    GuestRegs addresses[3];
    GuestRegs named = {0};
    GuestRegs called;
    GuestRegs regs;
    uint32_t selectors;
    uint32_t held;

    real_begin(true);
    held = real_held;
    for (uint32_t at = 0; at < 3U; at++) {
        addresses[at] = callback_asked(&client, true);
        host_expect_u32("a segment further down", addresses[at].ecx & DPMI_WORD, 0xF000U - at);
        host_expect_u32("a paragraph further on", addresses[at].edx & DPMI_WORD,
                        0x030EU + 16U * at);
    }
    named = client;
    named.eax = 0x0304;
    named.ecx = 0x9999F000U;
    named.edx = 0x9999031EU;
    real_31h(&named, false);
    host_expect_u32("no one's address, AX as it was", named.eax, 0x0304);
    named.ecx = 0x9999EFFFU;
    selectors = real_selectors();
    real_31h(&named, true);
    host_expect_u32("its selector given back", real_selectors(), selectors - 1U);
    real_31h(&named, false);
    host_expect_u32("the host's memory for it too", real_held, held + 2U);

    called = callback_reached(&addresses[1]);
    regs = called;
    host_expect("one given back goes on", callback_called(&regs) == CpuGoOn);
    host_expect("at the RETF after its HLT, nothing changed",
                vm.mode == CpuModeReal && memcmp(&regs, &called, sizeof(regs)) == 0);
    host_expect_u32("which is there", fake.memory[0xF030FU], 0xCB);
    vm.mode = CpuModeProtected;
    regs = callback_asked(&client, true);
    host_expect_u32("its place is the next one's", regs.edx, addresses[1].edx);
    regs = callback_asked(&client, true);
    host_expect_u32("then a new one", regs.edx & DPMI_WORD, 0x033EU);
    regs = callback_reached(&addresses[2]);
    host_expect("the third still its own", callback_called(&regs) == CpuGoOn);
    host_expect("in protected mode", vm.mode == CpuModeProtected);

    regs = callback_reached(&addresses[2]);
    regs.cs = 0xF030;
    regs.eip = 0x000F;
    vm.mode = CpuModeReal;
    host_expect("by another name, the RETF",
                callback_called(&regs) == CpuGoOn && vm.mode == CpuModeReal && regs.eip == 0x000F);
    dpmi_program_ends(&dpmi, &vm, REAL_PSP);
    host_expect("with the client they are gone", dpmi.callbacks == NULL);
    regs = callback_reached(&addresses[0]);
    host_expect("and none is called", callback_called(&regs) == CpuGoOn && vm.mode == CpuModeReal);
}

/*
 * A 32-bit client runs a program that is a 16-bit one, whose real-mode code
 * comes to the first one's callback: that runs as the client it is of.
 */
static void test_callback_of_outer(void)
{
    GuestRegs address;
    GuestRegs own;
    GuestRegs child;
    GuestRegs regs;
    DpmiClient *outer;
    DpmiClient *newest;
    cpu_next_t next = CpuStop;

    real_begin(true);
    outer = dpmi.client;
    address = callback_asked(&client, true);
    client.fs = client.cs;
    client.esp = 0x0600;
    regs = client;
    host_expect("an INT to real mode", dpmi_interrupt(&dpmi, &vm, REAL_VECTOR, &regs, &next));
    child = real_switched(CHILD_PSP, CHILD_AREA, false);
    own = callback_asked(&child, true);
    host_expect_u32("no address twice", own.edx & DPMI_WORD, 0x031EU);
    own.eax = 0x0304;
    own.ecx = address.ecx;
    own.edx = address.edx;
    real_31h(&own, false);

    fake.refuse_sets = true;
    callback_fails("no descriptor for its stack", &address);
    fake.refuse_sets = false;
    host_expect("the child's code still", dpmi.client == dpmi.newest && !vm.wide);
    vm.mode = CpuModeProtected;
    regs = child;
    regs.fs = child.cs;
    real_int(&regs);
    regs = callback_reached(&address);
    host_expect("called back", callback_called(&regs) == CpuGoOn);
    host_expect("the outer client's code runs", dpmi.client == outer && vm.wide);
    host_expect("the child the newest still", dpmi.newest != outer);
    host_expect_u32("the outer's own stack for handlers", regs.ss, outer->stack_selector);
    host_expect_u32("from its top", regs.esp, DPMI_STACK_SIZE - 12U);
    host_expect("the outer's data segments",
                regs.fs == client.fs && regs.gs == client.gs && regs.es == client.ds);
    host_expect("an INT to real mode", dpmi_interrupt(&dpmi, &vm, REAL_VECTOR, &regs, &next));
    host_expect_u32("not on the outer's area, which is in use", regs.ss, CALLER_STACK);
    host_expect_u32("but on down the child's stack", regs.esp, CALLER_SP - 6U);
    host_expect_u32("the outer's segments there", regs.ds, REAL_DATA);
    regs.esp = CALLER_SP;
    real_rom(&regs, DPMI_AT_RETURN + 1U);
    host_expect("back in the outer's", vm.mode == CpuModeProtected && dpmi.client == outer);
    regs.edi = BLOCK_AT;
    callback_ends(&regs);
    host_expect("and in the child's", vm.mode == CpuModeReal && dpmi.client != outer);
    host_expect("a 16-bit client again", dpmi.client == dpmi.newest && !vm.wide);

    /* A program the callback runs, a client too, is inside the child's all the same. */
    newest = dpmi.newest;
    regs = callback_reached(&address);
    host_expect("called back", callback_called(&regs) == CpuGoOn);
    real_int(&regs);
    (void) real_switched(CHILD_PSP + 1U, CHILD_AREA, true);
    dpmi_program_ends(&dpmi, &vm, CHILD_PSP + 1U);
    host_expect("the child the newest again", dpmi.newest == newest);
    regs.esp = CALLER_SP;
    real_rom(&regs, DPMI_AT_RETURN + 1U);
    host_expect("the outer's goes on", vm.mode == CpuModeProtected && dpmi.client == outer);

    /* The child ends inside the callback: what was above its switch goes with it, no more. */
    regs = callback_reached(&address);
    host_expect("called back", callback_called(&regs) == CpuGoOn && dpmi.client == outer);
    host_expect("an INT to real mode", dpmi_interrupt(&dpmi, &vm, REAL_VECTOR, &regs, &next));
    dpmi_program_ends(&dpmi, &vm, REAL_PSP);
    host_expect("the outer's program is not the one that ends", dpmi.newest != outer);
    dpmi_program_ends(&dpmi, &vm, CHILD_PSP);
    host_expect("the outer alone", dpmi.client == outer && dpmi.newest == outer && vm.wide);
    host_expect("its INT to go back to", dpmi.level != NULL && dpmi.level->under == NULL);
    regs.ss = REAL_AREA;
    regs.esp = DPMI_REAL_SP;
    real_rom(&regs, DPMI_AT_RETURN + 1U);
    host_expect("the outer goes on", vm.mode == CpuModeProtected && regs.esp == client.esp);
    regs = callback_reached(&address);
    host_expect("its callback is there", callback_called(&regs) == CpuGoOn);
    host_expect("in protected mode", vm.mode == CpuModeProtected);
}

/* The handler of a callback in a client that was in one already keeps off its stack. */
static void test_callback_of_locked(void)
{
    GuestRegs address;
    GuestRegs handler;
    GuestRegs regs;
    cpu_next_t next = CpuStop;

    real_begin(false);
    address = callback_asked(&client, true);
    handler = client;
    dpmi_handler_set(dpmi.client, 0x1C, (DpmiAddress) {PROCEDURE, client.cs});
    host_expect("a handler", dpmi_deliver(&dpmi, &vm, &handler, 0x1C));
    regs = handler;
    host_expect("which calls real mode", dpmi_interrupt(&dpmi, &vm, REAL_VECTOR, &regs, &next));
    (void) real_switched(CHILD_PSP, CHILD_AREA, true);
    regs = callback_reached(&address);
    host_expect("called back", callback_called(&regs) == CpuGoOn);
    host_expect_u32("on the handler's stack", regs.ss, handler.ss);
    host_expect_u32("below it", regs.esp, handler.esp - 6U);
}

static void test_callback_refused(void)
{
    GuestRegs address;
    GuestRegs regs;
    uint16_t selector = 0;
    uint16_t last = 0;
    uint32_t held;
    uint32_t count = 0;
    cpu_next_t next = CpuGoOn;

    real_begin(true);
    real_take_fails = real_takes + 1U;
    address = callback_asked(&client, false);
    host_expect_u32("no memory for one, DX as it was", address.edx, 0xD1D2D3D4U);
    host_expect("the table's second page and all after it",
                dpmi_selectors_take(&dpmi, &vm, CPU_SELECTORS - 512U, &selector));
    while (dpmi_selectors_take(&dpmi, &vm, 1, &selector)) {
        last = selector;
    }
    held = real_held;
    (void) callback_asked(&client, false);
    host_expect("no selector for it", dpmi.callbacks == NULL && real_held == held);
    dpmi_selectors_give(&dpmi, &vm, last, 1);

    address = callback_asked(&client, true);
    real_take_fails = real_takes + 1U;
    callback_fails("no memory for what is to go on", &address);
    host_expect("nothing left of it", dpmi.level == NULL && vm.mode == CpuModeReal);
    fake.refuse_sets = true;
    callback_fails("no descriptor for its stack", &address);
    host_expect("nor of this", dpmi.level == NULL && vm.mode == CpuModeReal);
    fake.refuse_sets = false;

    regs = callback_reached(&address);
    host_expect("called", callback_called(&regs) == CpuGoOn);
    regs.es = 0;
    regs.esp += 12U;
    regs.cs = dpmi_stub_selector(&dpmi);
    regs.eip = DPMI_AT_RETURN + 1U;
    dos.faulted = false;
    host_expect("back with no block", dpmi_halt(&dpmi, &vm, &regs, &next) && next == CpuStop);
    host_expect("the program ends", dos.faulted && dos.fault_vector == 12);

    real_begin(true);
    regs = client;
    regs.ds = 0;
    address = callback_asked(&regs, true);
    callback_fails("a block that is no memory", &address);

    real_begin(true);
    while (count <= CALLBACKS) {
        regs = client;
        regs.eax = 0x0303;
        host_expect("INT 31h", dpmi_interrupt(&dpmi, &vm, 0x31, &regs, &next));
        if ((regs.eflags & CPU_FLAG_CARRY) != 0) {
            break;
        }
        address = regs;
        count++;
    }
    host_expect_u32("as many as an offset can name", count, CALLBACKS);
    host_expect_u32("the last one's", address.edx & DPMI_WORD, 0xFFFEU);
    host_expect_u32("its segment", address.ecx & DPMI_WORD, 0xE031U);
    host_expect("not for want of a selector", dpmi_selectors_take(&dpmi, &vm, 1, &selector));
}

/* The registers of a raw switch at its HLT, to code at 5678h of @p cs, its stack at 0300h. */
static GuestRegs raw_registers(uint16_t cs, uint16_t data, uint32_t high)
{
    GuestRegs regs = client;

    regs.eax = 0xA1A20000U | data;
    regs.ecx = 0xA3A40000U | (data + 8U);
    regs.edx = 0xA5A60000U | data;
    regs.ebx = high | 0x0300U;
    regs.esi = 0xA7A80000U | cs;
    regs.edi = high | 0x5678U;
    regs.fs = 0x1111;
    regs.gs = 0x2222;
    regs.eflags = 0x0887;

    return regs;
}

/*
 * A client made while its parent has a handler at work and real mode's code
 * interrupted: its own stacks are free, and what the parent left stays.
 */
static void test_child_apart(void)
{
    const DpmiLevel *left;
    GuestRegs child;
    GuestRegs regs;

    real_begin(true);
    regs = client;
    real_int(&regs);
    host_expect("a handler over real mode", dpmi_enter_handler(&dpmi, &vm, &regs, 0x1C, 0));
    real_int(&regs);
    child = real_switched(CHILD_PSP, CHILD_AREA, true);
    regs = child;
    real_int(&regs);
    host_expect_u32("the child's own area", regs.ss, CHILD_AREA);
    host_expect_u32("from its top", regs.esp, DPMI_REAL_SP - 6U);
    host_expect("its handler", dpmi_enter_handler(&dpmi, &vm, &regs, 0x1C, 0));
    host_expect_u32("on its own stack for them", regs.ss, dpmi.client->stack_selector);
    host_expect_u32("from its top", regs.esp, DPMI_STACK_SIZE - 12U);

    /* The parent went to real mode by a raw switch, which the child's own does not undo. */
    real_begin(true);
    regs = raw_registers(0x1900, REAL_DATA, 0);
    real_rom(&regs, DPMI_AT_SWITCH + 1U);
    left = dpmi.level;
    (void) real_switched(CHILD_PSP, CHILD_AREA, true);
    regs = raw_registers(0x1900, REAL_DATA, 0);
    real_rom(&regs, DPMI_AT_SWITCH + 1U);
    host_expect("a level of its own", dpmi.level != left && dpmi.level->under == left);
    regs = raw_registers(client.cs, client.ds, 0);
    real_rom(&regs, DPMI_AT_SWITCH + 1U);
    host_expect("the parent's left", dpmi.level == left);
}

/* 0305h's routine, AL 0 with room for its answer and AL 1 with nothing to do, in both modes. */
static void test_state(bool wide)
{
    uint8_t expected[STATE_SIZE + 1U];
    uint8_t state[STATE_SIZE + 1U];
    GuestRegs answer;
    GuestRegs called;
    GuestRegs regs;

    real_begin(wide);
    answer = client;
    answer.eax = 0x99990305U;
    answer.ebx = answer.ecx = answer.esi = answer.edi = 0x88888888U;
    real_31h(&answer, true);
    host_expect_u32("the bytes it wants", answer.eax, 0x99990024U);
    host_expect("in real mode", answer.ebx == 0x8888F000U && answer.ecx == 0x88880304U);
    host_expect_u32("in protected mode, its segment", answer.esi,
                    0x88880000U | dpmi.client->rom_selector);
    host_expect_u32("its offset", answer.edi, wide ? 0x0304U : 0x88880304U);
    host_expect_u32("a RETF after its HLT", fake.memory[0xF0305U], 0xCB);

    for (uint32_t at = 0; at < 4U; at++) {
        bool real = at >= 2U;
        bool restores = at % 2U != 0;

        vm.mode = CpuModeProtected;
        memset(expected, 0xEE, sizeof(expected));
        host_expect("filled", cpu_write(&vm, client.ds, STATE_AT, expected, sizeof(expected)));
        called = client;
        called.eax = restores ? 0x9901U : 0x9900U;
        called.es = real ? REAL_DATA : client.ds;
        called.edi = wide && !real ? STATE_AT : 0x99990000U | STATE_AT;
        vm.mode = real ? CpuModeReal : CpuModeProtected;
        regs = called;
        real_rom(&regs, DPMI_AT_STATE + 1U);
        called.cs = regs.cs;
        called.eip = DPMI_AT_STATE + 1U;
        host_expect("no register changed", memcmp(&regs, &called, sizeof(regs)) == 0);
        host_expect("nor the mode", vm.mode == (real ? CpuModeReal : CpuModeProtected));
        vm.mode = CpuModeProtected;
        host_expect("read", cpu_read(&vm, client.ds, STATE_AT, state, sizeof(state)));
        if (!restores) {
            memset(expected, 0, STATE_SIZE);
        }
        host_expect("its room, and no more", memcmp(state, expected, sizeof(state)) == 0);
    }
}

static void raw_expect(const GuestRegs *regs, const GuestRegs *asked, uint32_t esp, uint32_t eip)
{
    host_expect("the segments asked", regs->ds == (uint16_t) asked->eax &&
                                          regs->es == (uint16_t) asked->ecx &&
                                          regs->ss == (uint16_t) asked->edx);
    host_expect_u32("the code's", regs->cs, asked->esi & DPMI_WORD);
    host_expect_u32("where it goes on", regs->eip, eip);
    host_expect_u32("the stack", regs->esp, esp);
    host_expect("FS and GS none", regs->fs == 0 && regs->gs == 0);
    host_expect_u32("EBP goes along", regs->ebp, asked->ebp);
    host_expect_u32("and the flags", regs->eflags, asked->eflags);
}

static void test_raw_switch(bool wide)
{
    GuestRegs answer;
    GuestRegs there;
    GuestRegs back;
    GuestRegs regs;
    uint32_t top;

    real_begin(wide);
    answer = client;
    answer.eax = 0x99990306U;
    answer.ebx = answer.ecx = answer.esi = answer.edi = 0x88888888U;
    real_31h(&answer, true);
    host_expect_u32("AX as it was", answer.eax, 0x99990306U);
    host_expect("in real mode", answer.ebx == 0x8888F000U && answer.ecx == 0x88880306U);
    host_expect_u32("in protected mode, its segment", answer.esi,
                    0x88880000U | dpmi.client->rom_selector);
    host_expect_u32("its offset", answer.edi, wide ? 0x0306U : 0x88880306U);

    there = raw_registers(0x1900, REAL_DATA, 0x99990000U);
    regs = there;
    real_rom(&regs, DPMI_AT_SWITCH + 1U);
    host_expect("to real mode", vm.mode == CpuModeReal);
    raw_expect(&regs, &there, 0x0300, 0x5678);

    /* A handler of the client's over real mode's code has the segments the switch left. */
    top = wide ? DPMI_STACK_SIZE - 12U : DPMI_STACK_SIZE - 6U;
    back = regs;
    host_expect("a handler", dpmi_enter_handler(&dpmi, &vm, &regs, 0x1C, 0));
    host_expect("the host's stack from its top",
                regs.ss == dpmi.client->stack_selector && regs.esp == top);
    host_expect("the segments", regs.ds == there.ds && regs.es == there.es && regs.fs == 0x1111 &&
                                    regs.gs == 0x2222);
    regs.esp = DPMI_STACK_SIZE;
    real_rom(&regs, DPMI_AT_RETURN + 1U);
    host_expect("real mode's code goes on",
                vm.mode == CpuModeReal && memcmp(&regs, &back, sizeof(regs)) == 0);

    /* Real mode's IOPL and nested task's bits are nothing to protected mode's code. */
    back = raw_registers(client.cs, client.ds, wide ? 0x00120000U : 0x99990000U);
    regs = back;
    regs.eflags |= 0x7000U;
    real_rom(&regs, DPMI_AT_SWITCH + 1U);
    host_expect("and back", vm.mode == CpuModeProtected);
    raw_expect(&regs, &back, wide ? 0x00120300U : 0x0300U, wide ? 0x00125678U : 0x5678U);
    host_expect("with nothing to go back to", dpmi.level == NULL);
}

/* The switch inside a handler, and what is entered then goes on down that handler's stack. */
static void test_raw_switch_inside(void)
{
    GuestRegs handler;
    GuestRegs regs;
    cpu_next_t next = CpuGoOn;

    real_begin(true);
    /* An INT's way back is used up, so that what the switch keeps lies where that was. */
    regs = client;
    host_expect("an INT", dpmi_interrupt(&dpmi, &vm, REAL_VECTOR, &regs, &next));
    regs.esp = DPMI_REAL_SP;
    real_rom(&regs, DPMI_AT_RETURN + 1U);
    regs = raw_registers(0x1900, REAL_AREA, 0);
    real_rom(&regs, DPMI_AT_SWITCH + 1U);
    regs.esp = DPMI_REAL_SP;
    real_rom(&regs, DPMI_AT_RETURN + 1U);
    host_expect("nothing returns to a switch", vm.mode == CpuModeReal && dpmi.level != NULL);
    regs = raw_registers(client.cs, client.ds, 0);
    real_rom(&regs, DPMI_AT_SWITCH + 1U);
    host_expect("back", vm.mode == CpuModeProtected && dpmi.level == NULL);

    handler = client;
    host_expect("a handler", dpmi_enter_handler(&dpmi, &vm, &handler, 0x1C, 0));
    regs = raw_registers(0x1900, REAL_DATA, 0);
    regs.ss = handler.ss;
    regs.esp = handler.esp - 0x20U;
    real_rom(&regs, DPMI_AT_SWITCH + 1U);
    host_expect("another over real mode", dpmi_enter_handler(&dpmi, &vm, &regs, 0x1C, 0));
    host_expect_u32("on the first one's stack", regs.ss, handler.ss);
    host_expect_u32("below where it switched", regs.esp, handler.esp - 0x20U - 12U);

    real_begin(true);
    real_take_fails = real_takes + 1U;
    regs = raw_registers(0x1900, REAL_DATA, 0);
    regs.cs = dpmi_stub_selector(&dpmi);
    regs.eip = DPMI_AT_SWITCH + 1U;
    host_expect("no memory for it", dpmi_halt(&dpmi, &vm, &regs, &next) && next == CpuStop);
    host_expect("the program ends", dos.faulted && dos.fault_vector == 12);
    dpmi_program_ends(&dpmi, &vm, REAL_PSP);
    regs.cs = DOS_STUB_SEGMENT;
    host_expect("no one's without a client", !dpmi_halt(&dpmi, &vm, &regs, &next));
}

void test_vmhost_dpmi_real(void)
{
    test_callback(false);
    test_callback(true);
    test_callback_inside();
    test_callback_given_back();
    test_callback_of_outer();
    test_callback_of_locked();
    test_callback_refused();
    test_child_apart();
    test_state(false);
    test_state(true);
    test_raw_switch(false);
    test_raw_switch(true);
    test_raw_switch_inside();
    free(vm.segments);
    vm.segments = NULL;
}
