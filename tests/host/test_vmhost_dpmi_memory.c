/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A DPMI client's memory (ADR-339) on the fake backend. What INT 31h and INT
 * 21h answer is held by D3MEM's own run (run.dpmi_mem16 and run.dpmi_mem32);
 * here is what its lines leave out: where each block and each of its
 * selectors lies, what is given back and when, a program's limit, and memory
 * that runs out half-way.
 */
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <stdint.h>

#include "dos_calls.h"
#include "dpmi.h"
#include "dpmi_state.h"
#include "host_test.h"
#include "segments.h"
#include "vmhost_fake.h"

#define POOL_PSP 0x1000U
#define POOL_DATA 0x1200U
#define POOL_AREA 0x1400U
#define POOL_SP 0x0800U
/* The one header of DOS's chain, all of it free, and the block it is before. */
#define POOL_CHAIN 0x2000U
#define POOL_FIRST (POOL_CHAIN + 1U)
#define POOL_PARAGRAPHS 0x6000U
/* The machine's kilobytes above 1 MB, whatever the arena has. */
#define POOL_MACHINE 0x8000U
/* The first block of the arena is the handlers' stack. */
#define POOL_BLOCK (VMHOST_FAKE_ARENA_BASE + DPMI_STACK_SIZE)
#define POOL_FREE (VMHOST_FAKE_ARENA_SIZE - DPMI_STACK_SIZE)

static Vm vm;
static VmhostFake fake;
static Dos dos;
static DosMemory chain;
static Dpmi dpmi;
static uint32_t pool_held;
static uint32_t pool_takes;
/* Which of the host's requests for its own memory finds none, counted from 1. */
static uint32_t pool_take_fails;
/* The client's DS, over POOL_DATA. */
static uint16_t pool_data;

static void *pool_take(void *context, uint32_t size)
{
    (void) context;
    if (++pool_takes == pool_take_fails) {
        return NULL;
    }
    pool_held++;

    return calloc(1, size);
}

static void pool_give(void *context, void *memory)
{
    (void) context;
    pool_held--;
    free(memory);
}

/* A device's memory, 64 KB at physical FC000000h, which the guest has at 9000000h. */
static uint32_t pool_device(void *context, uint32_t address)
{
    (void) context;

    return address >= 0xFC000000U && address < 0xFC010000U ? address - 0xF3000000U : 0;
}

static const DpmiOs pool_os = {pool_take, pool_give, pool_device};
static const DosOs pool_dos_os = {0};

/* The switch, from real mode. */
static void pool_switch(bool wide)
{
    GuestRegs regs;
    cpu_next_t next;

    memset(&regs, 0, sizeof(regs));
    regs.eax = wide ? 1U : 0U;
    regs.esp = POOL_SP;
    regs.eip = DPMI_AT_ENTRY + 1U;
    regs.cs = DOS_STUB_SEGMENT;
    regs.ds = POOL_DATA;
    regs.ss = POOL_DATA;
    regs.es = POOL_AREA;
    host_expect("a client", dpmi_halt(&dpmi, &vm, &regs, &next) && vm.mode == CpuModeProtected);
    pool_data = regs.ds;
}

static void pool_begin(bool wide, uint32_t limit)
{
    const DpmiAmounts amounts = {POOL_MACHINE, limit};

    free(vm.segments);
    vmhost_fake_start(&vm, &fake, NULL, 0);
    vm.low = true;
    fake.only_given = true;
    pool_held = 0;
    pool_takes = 0;
    pool_take_fails = 0;
    dos_start(&vm, &dos, &pool_dos_os, NULL, POOL_PSP);
    fake.memory[POOL_CHAIN * 16U] = 'Z';
    host_expect("DOS's chain", cpu_low_write16(&vm, POOL_CHAIN, 3, POOL_PARAGRAPHS) &&
                                   dos_memory_start(&vm, &chain, POOL_CHAIN));
    dpmi_start(&dpmi, &pool_os, NULL, &dos, &chain, &amounts);
    pool_switch(wide);
}

/* A call's registers: BX:CX and SI:DI by doublewords, as the memory calls take them, and DX. */
static GuestRegs pool_regs(uint32_t function, uint32_t bx_cx, uint32_t si_di, uint32_t edx)
{
    GuestRegs regs;

    memset(&regs, 0, sizeof(regs));
    regs.eax = function;
    regs.ebx = bx_cx >> 16;
    regs.ecx = bx_cx & 0xFFFFU;
    regs.esi = si_di >> 16;
    regs.edi = si_di & 0xFFFFU;
    regs.edx = edx;

    return regs;
}

static void pool_call(uint8_t vector, GuestRegs *regs, bool good)
{
    cpu_next_t next = CpuStop;

    regs->eflags = good ? CPU_FLAG_CARRY : 0;
    host_expect("a call of the host's",
                dpmi_interrupt(&dpmi, &vm, vector, regs, &next) && next == CpuGoOn);
    host_expect_u32("the carry says", regs->eflags & CPU_FLAG_CARRY, good ? 0U : CPU_FLAG_CARRY);
}

static GuestRegs pool_31h(uint32_t function, uint32_t bx_cx, uint32_t si_di, bool good)
{
    GuestRegs regs = pool_regs(function, bx_cx, si_di, 0);

    pool_call(0x31, &regs, good);

    return regs;
}

/* 0100h to 0102h: BX paragraphs, DX a selector. */
static GuestRegs pool_dos(uint32_t function, uint16_t paragraphs, uint16_t selector, bool good)
{
    GuestRegs regs = pool_regs(function, (uint32_t) paragraphs << 16, 0, selector);

    pool_call(0x31, &regs, good);

    return regs;
}

/* INT 21h 48h, 49h and 4Ah: EBX paragraphs, ES a selector. */
static GuestRegs pool_21h(uint32_t function, uint32_t paragraphs, uint16_t selector, bool good)
{
    GuestRegs regs = pool_regs(function, 0, 0, 0);

    regs.ebx = paragraphs;
    regs.es = selector;
    pool_call(0x21, &regs, good);

    return regs;
}

static uint32_t pool_address(const GuestRegs *regs)
{
    return (regs->ebx << 16) | (regs->ecx & 0xFFFFU);
}

static uint32_t pool_handle(const GuestRegs *regs)
{
    return (regs->esi << 16) | (regs->edi & 0xFFFFU);
}

static void pool_covers(const char *what, uint16_t selector, uint32_t base, uint32_t limit)
{
    CpuDescriptor descriptor = {0, 0};
    uint32_t got;

    host_expect(what, cpu_segment_get(&vm, selector, &descriptor));
    host_expect_u32("its base",
                    (descriptor.low >> 16) | ((descriptor.high & 0xFFU) << 16) |
                        (descriptor.high & 0xFF000000U),
                    base);
    got = (descriptor.low & 0xFFFFU) | (descriptor.high & 0x000F0000U);
    if ((descriptor.high & 0x00800000U) != 0) {
        got = (got << 12) | 0xFFFU;
    }
    host_expect_u32("its limit", got, limit);
    host_expect_u32("data of the client's", (descriptor.high >> 8) & 0xFFU, DPMI_DATA);
}

static uint16_t pool_after(uint16_t selector, uint32_t count)
{
    return (uint16_t) (selector + count * 8U);
}

static uint32_t pool_selectors(void)
{
    uint32_t count = 0;

    for (uint32_t index = 0; index < CPU_SELECTORS; index++) {
        count += cpu_selector_taken(&vm, CPU_SELECTOR(index)) ? 1U : 0U;
    }

    return count;
}

static uint32_t pool_dos_size(uint16_t block)
{
    uint16_t paragraphs = 0;

    host_expect("a block of DOS's", dos_memory_size(&vm, block, &paragraphs));

    return paragraphs;
}

static uint32_t pool_long(uint32_t linear)
{
    uint32_t value = 0;

    host_expect("read", vm.backend->read(&vm, linear, &value, sizeof(value)));

    return value;
}

static void pool_put(uint32_t linear, uint32_t value)
{
    host_expect("written", vm.backend->write(&vm, linear, &value, sizeof(value)));
}

/* A 16-bit client's block has a selector for each 64 KB, and those it no longer needs go. */
static void test_pool_dos_narrow(void)
{
    uint32_t before;
    GuestRegs regs;
    uint16_t selector;

    pool_begin(false, DPMI_NO_LIMIT);
    before = pool_selectors();
    regs = pool_dos(0x0100, 0x1001, 0, true);
    host_expect_u32("DOS's first block", regs.eax, POOL_FIRST);
    host_expect_u32("the program's", fake.memory[POOL_CHAIN * 16U + 2U], POOL_PSP >> 8);
    selector = (uint16_t) regs.edx;
    pool_covers("the first over all of it", selector, POOL_FIRST * 16U, 0x1000F);
    pool_covers("the second over the rest", pool_after(selector, 1), POOL_FIRST * 16U + 0x10000U,
                0x000F);
    host_expect_u32("two of them", pool_selectors(), before + 2U);

    host_expect_u32("cut", pool_dos(0x0102, 0x0801, selector, true).eax, POOL_FIRST);
    pool_covers("what is left", selector, POOL_FIRST * 16U, 0x800F);
    host_expect_u32("by one", pool_selectors(), before + 1U);
    host_expect_u32("DOS knows", pool_dos_size(POOL_FIRST), 0x0801);
    regs = pool_dos(0x0102, 0x1000, selector, false);
    host_expect_u32("never to 64 KB again", regs.eax, 0x0102);
    host_expect_u32("nor is it said how far", regs.ebx, 0x1000);
    pool_covers("as it was", selector, POOL_FIRST * 16U, 0x800F);
    (void) pool_dos(0x0102, 0x0FFF, selector, true);
    pool_covers("but almost", selector, POOL_FIRST * 16U, 0xFFEF);
    host_expect_u32("DOS again", pool_dos_size(POOL_FIRST), 0x0FFF);

    regs = pool_regs(0x0101, 0, 0, selector);
    regs.ds = selector;
    regs.fs = (uint16_t) (selector & 0xFFF8U) | 4U;
    regs.gs = pool_data;
    pool_call(0x31, &regs, true);
    host_expect_u32("AX as it was", regs.eax, 0x0101);
    host_expect_u32("DS null", regs.ds, 0);
    host_expect_u32("FS too, whatever privilege it asked", regs.fs, 0);
    host_expect_u32("GS another's", regs.gs, pool_data);
    host_expect_u32("no selector left", pool_selectors(), before);
    host_expect_u32("a block no more", pool_dos(0x0101, 0, selector, false).eax, 0x0101);
    regs = pool_dos(0x0100, 0xFFFF, 0, false);
    host_expect_u32("DOS's error", regs.eax, 8);
    host_expect_u32("and all of the chain free", regs.ebx, POOL_PARAGRAPHS);
}

/* A 32-bit client's has one selector, whatever its size, and may grow as far as DOS lets it. */
static void test_pool_dos_wide(void)
{
    uint32_t before;
    GuestRegs regs;
    uint16_t selector;

    pool_begin(true, DPMI_NO_LIMIT);
    before = pool_selectors();
    regs = pool_dos(0x0100, 0x0010, 0, true);
    selector = (uint16_t) regs.edx;
    (void) pool_dos(0x0102, 0x2800, selector, true);
    pool_covers("grown past 64 KB", selector, POOL_FIRST * 16U, 0x27FFF);
    regs = pool_dos(0x0102, 0xFFFF, selector, false);
    host_expect_u32("DOS's error", regs.eax, 8);
    host_expect_u32("how far it could", regs.ebx, POOL_PARAGRAPHS);
    pool_covers("as it was", selector, POOL_FIRST * 16U, 0x27FFF);
    /* DOS has made it all it could be, though: 4Ah does, when it fails. */
    host_expect_u32("DOS's block", pool_dos_size(POOL_FIRST), POOL_PARAGRAPHS);
    (void) pool_dos(0x0102, 0x2800, selector, true);
    host_expect_u32("one selector", pool_selectors(), before + 1U);
    host_expect_u32("no block of its own", pool_dos(0x0102, 1, pool_data, false).eax, 0x0102);

    /* A block with neither a note nor a selector is DOS's again at once. */
    pool_take_fails = pool_takes + 1U;
    host_expect_u32("no room for its note", pool_dos(0x0100, 1, 0, false).eax, 0x0100);
    fake.refuse_sets = true;
    host_expect_u32("no selector", pool_dos(0x0100, 1, 0, false).eax, 0x0100);
    fake.refuse_sets = false;
    host_expect_u32("none kept", pool_selectors(), before + 1U);
    host_expect_u32("the chain as before", pool_dos(0x0100, 0xFFFF, 0, false).ebx,
                    POOL_PARAGRAPHS - 0x2800U - 1U);
}

/* A block grows into another place with what it held, and is cut where it is. */
static void test_pool_blocks(void)
{
    GuestRegs regs;

    pool_begin(true, DPMI_NO_LIMIT);
    regs = pool_31h(0x0501, 1, 0, true);
    host_expect_u32("the first after the stack", pool_address(&regs), POOL_BLOCK);
    host_expect_u32("its handle the same", pool_handle(&regs), POOL_BLOCK);
    host_expect_u32("a page", fake.reserved, DPMI_STACK_SIZE + 0x1000U);
    host_expect_u32("none of nothing", pool_31h(0x0501, 0, 0, false).eax, 0x0501);
    (void) pool_31h(0x0501, 0xFFFFFFFFU, 0, false);
    (void) pool_31h(0x0501, POOL_FREE - 0x0FFFU, 0, false);
    host_expect_u32("nor of more than there is", fake.reserved, DPMI_STACK_SIZE + 0x1000U);

    pool_put(POOL_BLOCK, 0x11223344U);
    pool_put(POOL_BLOCK + 0x0FFCU, 0x55667788U);
    regs = pool_31h(0x0503, 0x2001, POOL_BLOCK, true);
    host_expect_u32("elsewhere", pool_address(&regs), POOL_BLOCK + 0x1000U);
    host_expect_u32("and its handle", pool_handle(&regs), POOL_BLOCK + 0x1000U);
    host_expect_u32("three pages more", fake.reserved, DPMI_STACK_SIZE + 0x4000U);
    host_expect_u32("the first of what it held", pool_long(POOL_BLOCK + 0x1000U), 0x11223344U);
    host_expect_u32("and the last", pool_long(POOL_BLOCK + 0x1FFCU), 0x55667788U);
    host_expect_u32("the old one given back", fake.released_at, POOL_BLOCK);
    (void) pool_31h(0x0502, 0, POOL_BLOCK, false);

    regs = pool_31h(0x0503, 0x1001, POOL_BLOCK + 0x1000U, true);
    host_expect_u32("where it was", pool_address(&regs), POOL_BLOCK + 0x1000U);
    host_expect_u32("cut there", fake.shrunk_at, POOL_BLOCK + 0x1000U);
    host_expect_u32("to two pages", fake.shrunk_to, 0x2000);
    (void) pool_31h(0x0503, 0, POOL_BLOCK + 0x1000U, false);
    (void) pool_31h(0x0503, 0x1000, POOL_BLOCK + 0x2000U, false);
    host_expect_u32("no memory taken by either", fake.reserved, DPMI_STACK_SIZE + 0x4000U);
    (void) pool_31h(0x0502, 0, POOL_BLOCK + 0x1000U, true);
    host_expect_u32("given back", fake.released_at, POOL_BLOCK + 0x1000U);
    host_expect_u32("twice in all", fake.released, 2);
    (void) pool_31h(0x0502, 0, POOL_BLOCK + 0x1000U, false);

    pool_take_fails = pool_takes + 1U;
    (void) pool_31h(0x0501, 0x1000, 0, false);
    host_expect_u32("no room for its note", fake.released, 3);
    (void) pool_31h(0x0504, 0x1000, 0, false);
}

/* What there is after all else is had: a grown block needs room for both until it has moved. */
static void test_pool_blocks_full(void)
{
    uint32_t most = POOL_FREE - 0x1000U;
    GuestRegs regs;

    pool_begin(false, DPMI_NO_LIMIT);
    regs = pool_31h(0x0501, 0x1000, 0, true);
    (void) pool_31h(0x0503, most + 1U, POOL_BLOCK, false);
    host_expect_u32("the block still there", fake.released, 0);
    regs = pool_31h(0x0503, most, POOL_BLOCK, true);
    host_expect_u32("all of it", pool_address(&regs), POOL_BLOCK + 0x1000U);
    (void) pool_31h(0x0501, 1, 0, false);
}

static void pool_amounts(const char *what, uint32_t largest)
{
    GuestRegs regs = pool_regs(0x0500, 0, 0, 0);
    uint32_t expected[12] = {largest,           largest / 4096U, largest / 4096U,
                             POOL_MACHINE / 4U, largest / 4096U, largest / 4096U,
                             POOL_MACHINE / 4U, largest / 4096U, 0,
                             0xFFFFFFFFU,       0xFFFFFFFFU,     0xFFFFFFFFU};
    uint32_t got[13];

    memset(got, 0x5A, sizeof(got));
    host_expect("the buffer", cpu_low_write(&vm, POOL_DATA, 0x0100, got, sizeof(got)));
    regs.es = pool_data;
    regs.edi = 0x0100;
    pool_call(0x31, &regs, true);
    host_expect("read back", cpu_low_read(&vm, POOL_DATA, 0x0100, got, sizeof(got)));
    host_expect_u32(what, got[0], largest);
    host_expect("the others by it", memcmp(got, expected, sizeof(expected)) == 0);
    host_expect_u32("and no more than twelve", got[12], 0x5A5A5A5AU);
}

/* The settings' limit is all clients' together, and says nothing of the machine's own. */
static void test_pool_limit(void)
{
    GuestRegs regs;

    pool_begin(false, DPMI_NO_LIMIT);
    pool_amounts("all there is", POOL_FREE);
    regs = pool_regs(0x0500, 0, 0, 0);
    pool_call(0x31, &regs, false);

    pool_begin(false, 1024);
    pool_amounts("the limit", 0x100000U);
    (void) pool_31h(0x0501, 0x100001U, 0, false);
    (void) pool_31h(0x0501, 0x2000, 0, true);
    pool_amounts("less what is had", 0xFE000U);
    (void) pool_31h(0x0503, 0x100000U, POOL_BLOCK, true);
    pool_amounts("one block may be all of it", 0);
    (void) pool_31h(0x0503, 0x100001U, POOL_BLOCK + 0x2000U, false);
    (void) pool_31h(0x0501, 1, 0, false);
    (void) pool_31h(0x0503, 0x10000U, POOL_BLOCK + 0x2000U, true);
    (void) pool_dos(0x0100, 0x0100, 0, true);
    pool_amounts("DOS's memory is none of it", 0xF0000U);
    regs = pool_21h(0x4800, 0x0100, 0, true);
    pool_amounts("48h's is", 0xEF000U);

    vm.mode = CpuModeReal;
    dos.psp = POOL_PSP + 0x20U;
    pool_switch(false);
    (void) pool_31h(0x0501, 0xEF001U, 0, false);
    (void) pool_31h(0x0502, 0, POOL_BLOCK + 0x2000U, false);
    regs = pool_31h(0x0501, 0xEF000U, 0, true);
    host_expect("the inner client has the rest", pool_address(&regs) != 0);

    pool_begin(true, POOL_FREE / 1024U + 4U);
    pool_amounts("a limit past what is free", POOL_FREE);
}

typedef struct
{
    uint16_t function;
    uint32_t linear;
    uint32_t size;
    bool good;
} PoolRange;

static void test_pool_paging(void)
{
    static const PoolRange ranges[] = {
        {0x0600, POOL_BLOCK, 0x2000, true},
        {0x0600, POOL_BLOCK + 0x1FFFU, 1, true},
        {0x0600, POOL_BLOCK + 0x2000U, 1, false},
        {0x0600, POOL_BLOCK + 0x2000U, 0, true},
        {0x0600, POOL_BLOCK, 0xFFFFFFFFU, false},
        {0x0600, 0, CPU_MEMORY_SIZE, true},
        {0x0601, 0x7F000000U, 0x1000, false},
        {0x0601, POOL_BLOCK, 0x2000, true},
        {0x0602, 0x000A0000U, 0x1000, true},
        {0x0602, POOL_BLOCK, 0x1000, false},
        {0x0603, 0x000FFFFFU, 1, true},
        {0x0603, CPU_MEMORY_SIZE, 0, false},
        {0x0605, POOL_BLOCK, 0x1000, false},
        {0x0700, POOL_BLOCK, 0x1000, false},
        {0x0701, 0x000A0000U, 0x1000, false},
        {0x0702, POOL_BLOCK, 0x1000, true},
        {0x0702, 0x000A0000U, 0x1000, false},
        {0x0703, POOL_BLOCK, 0x2000, true},
        {0x0703, POOL_BLOCK + 0x1000U, 0x7F000000U, false},
        {0x0704, POOL_BLOCK, 0x1000, false},
    };
    GuestRegs regs;

    pool_begin(true, DPMI_NO_LIMIT);
    (void) pool_31h(0x0501, 0x2000, 0, true);
    for (size_t at = 0; at < sizeof(ranges) / sizeof(ranges[0]); at++) {
        regs = pool_31h(ranges[at].function, ranges[at].linear, ranges[at].size, ranges[at].good);
        host_expect_u32("AX as it was", regs.eax, ranges[at].function);
    }
    regs = pool_31h(0x0604, 0x12345678U, 0, true);
    host_expect_u32("a page's size", pool_address(&regs), 0x1000);
}

static void test_pool_physical(void)
{
    GuestRegs regs;

    pool_begin(true, DPMI_NO_LIMIT);
    regs = pool_31h(0x0800, 0x000A0000U, 0x00010000U, true);
    host_expect_u32("the video memory where it is", pool_address(&regs), 0x000A0000U);
    regs = pool_31h(0x0800, 0xFFFF0000U, 0x00010000U, true);
    host_expect_u32("the ROM", pool_address(&regs), 0x000F0000U);
    regs = pool_31h(0x0800, 0xFFFFFFF0U, 0x10, true);
    host_expect_u32("its last paragraph", pool_address(&regs), 0x000FFFF0U);
    regs = pool_31h(0x0800, 0xFFFF0000U, 0x00010001U, false);
    host_expect_u32("not past it", pool_address(&regs), 0xFFFF0000U);
    (void) pool_31h(0x0800, 0xFFFEFFFFU, 1, false);
    (void) pool_31h(0x0800, 0x000FFFFFU, 1, true);
    (void) pool_31h(0x0800, 0x000FFFFFU, 2, false);
    (void) pool_31h(0x0800, CPU_MEMORY_SIZE, 0, false);
    (void) pool_31h(0x0801, 0x000A0000U, 0, false);
    regs = pool_31h(0x0800, 0xFC000000U, 0x00010000U, true);
    host_expect_u32("a device's memory", pool_address(&regs), 0x09000000U);
    regs = pool_31h(0x0800, 0xFC001000U, 0x00100000U, true);
    host_expect_u32("from anywhere in it, more than there is", pool_address(&regs), 0x09001000U);
    regs = pool_31h(0x0800, 0xFC010000U, 0x1000, false);
    host_expect_u32("where there is none", pool_address(&regs), 0xFC010000U);
}

/* DOS's own calls: memory past the megabyte, by a selector for each 64 KB of a 16-bit client's. */
static void test_pool_program_narrow(void)
{
    uint32_t before;
    GuestRegs regs;
    uint16_t selector;

    pool_begin(false, DPMI_NO_LIMIT);
    before = pool_selectors();
    regs = pool_21h(0x4800, 0x77771800U, 0, true);
    selector = (uint16_t) regs.eax;
    pool_covers("all of it", selector, POOL_BLOCK, 0x17FFF);
    pool_covers("then the rest", pool_after(selector, 1), POOL_BLOCK + 0x10000U, 0x7FFF);
    regs = pool_21h(0x4900, 0, selector, true);
    host_expect_u32("AX as it was", regs.eax, 0x4900);
    host_expect_u32("ES null", regs.es, 0);
    host_expect_u32("the memory back", fake.released_at, POOL_BLOCK);
    host_expect_u32("the selectors too", pool_selectors(), before);
    dos.last_error = 0;
    host_expect_u32("no block of its own", pool_21h(0x4900, 0, selector, false).eax, 9);
    host_expect_u32("which 59h would say", dos.last_error, 9);
    host_expect_u32("nor to resize", pool_21h(0x4A00, 1, pool_data, false).eax, 9);

    regs = pool_21h(0x4800, 0xFFFFU, 0, false);
    host_expect_u32("too large", regs.eax, 8);
    host_expect_u32("the most 16 bits ask for", regs.ebx, 0xFFFE);
    (void) pool_21h(0x4800, 0xFFFEU, 0, true);

    regs = pool_21h(0x4800, 0x10, 0, true);
    selector = (uint16_t) regs.eax;
    regs = pool_21h(0x4A00, 0x1000, selector, false);
    host_expect_u32("never to 64 KB", regs.eax, 8);
    host_expect_u32("ES as it was", regs.es, selector);
    (void) pool_21h(0x4A00, 0x0FFF, selector, true);
    (void) pool_21h(0x4900, 0, selector, true);
}

static void test_pool_program_wide(void)
{
    CpuDescriptor descriptor = {0, 0};
    GuestRegs regs;
    uint16_t selector;

    pool_begin(true, DPMI_NO_LIMIT);
    regs = pool_21h(0x4800, 0x00010000U, 0, true);
    selector = (uint16_t) regs.eax;
    pool_covers("a megabyte", selector, POOL_BLOCK, 0xFFFFF);
    pool_put(POOL_BLOCK, 0x11223344U);
    (void) pool_21h(0x4A00, 0x20, selector, true);
    pool_covers("cut where it is", selector, POOL_BLOCK, 0x1FF);
    host_expect_u32("to a page", fake.shrunk_to, 0x1000);
    regs = pool_21h(0x4A00, 0x00020000U, selector, true);
    host_expect_u32("ES as it was", regs.es, selector);
    pool_covers("grown elsewhere", selector, POOL_BLOCK + 0x100000U, 0x1FFFFF);
    host_expect_u32("with what it held", pool_long(POOL_BLOCK + 0x100000U), 0x11223344U);
    host_expect("its descriptor in pages", cpu_segment_get(&vm, selector, &descriptor) &&
                                               (descriptor.high & 0x00800000U) != 0);

    regs = pool_21h(0x4800, 0xFFFFFFFFU, 0, false);
    host_expect_u32("too large", regs.eax, 8);
    host_expect_u32("all there is", regs.ebx, (VMHOST_FAKE_ARENA_SIZE - fake.reserved) / 16U);
    (void) pool_21h(0x4A00, 0x10000001U, selector, false);
    regs = pool_21h(0x4800, 0, 0, true);
    pool_covers("one of nothing has a byte", (uint16_t) regs.eax, POOL_BLOCK + 0x300000U, 0);

    fake.refuse_sets = true;
    fake.released = 0;
    regs = pool_21h(0x4800, 1, 0, false);
    host_expect_u32("no selector, no block", fake.released, 1);
}

/* A block is given back and resized by its own kind's calls alone, whichever it is (PROVISIONAL).
 */
static void test_pool_kinds(void)
{
    GuestRegs regs;
    uint16_t of_dos;
    uint16_t of_program;
    uint32_t linear = POOL_BLOCK + 0x1000U;

    pool_begin(true, DPMI_NO_LIMIT);
    of_dos = (uint16_t) pool_dos(0x0100, 0x0100, 0, true).edx;
    regs = pool_31h(0x0501, 0x1000, 0, true);
    host_expect_u32("a block of 0501h's", pool_address(&regs), POOL_BLOCK);
    of_program = (uint16_t) pool_21h(0x4800, 0x0100, 0, true).eax;
    pool_covers("48h's after it", of_program, linear, 0x0FFF);

    (void) pool_dos(0x0101, 0, of_program, false);
    (void) pool_dos(0x0102, 0x0010, of_program, false);
    (void) pool_21h(0x4900, 0, of_dos, false);
    (void) pool_21h(0x4A00, 0x0010, of_dos, false);
    (void) pool_31h(0x0502, 0, linear, false);
    (void) pool_31h(0x0503, 0x0800, linear, false);
    (void) pool_31h(0x0502, 0, POOL_FIRST * 16U, false);
    host_expect_u32("nothing given back", fake.released, 0);
    host_expect_u32("nor by DOS", pool_dos_size(POOL_FIRST), 0x0100);
    pool_covers("48h's as it was", of_program, linear, 0x0FFF);
    pool_covers("0100h's too", of_dos, POOL_FIRST * 16U, 0x0FFF);
    (void) pool_dos(0x0101, 0, of_dos, true);
    (void) pool_21h(0x4900, 0, of_program, true);
    (void) pool_31h(0x0502, 0, POOL_BLOCK, true);
}

/* The client's end: the memory past the megabyte back, DOS's left to DOS. */
static void test_pool_end(void)
{
    pool_begin(false, DPMI_NO_LIMIT);
    (void) pool_dos(0x0100, 0x0100, 0, true);
    (void) pool_31h(0x0501, 0x1000, 0, true);
    (void) pool_21h(0x4800, 0x1800, 0, true);
    fake.released = 0;
    dpmi_program_ends(&dpmi, &vm, POOL_PSP);
    host_expect("in real mode", vm.mode == CpuModeReal && dpmi.client == NULL);
    host_expect_u32("two blocks and the stack back", fake.released, 3);
    host_expect_u32("no selector", pool_selectors(), 0);
    host_expect_u32("the table alone kept", pool_held, 1);
    host_expect_u32("DOS's block still the program's", pool_dos_size(POOL_FIRST), 0x0100);
    host_expect_u32("by its header", fake.memory[POOL_CHAIN * 16U + 2U], POOL_PSP >> 8);
}

void test_vmhost_dpmi_memory(void)
{
    test_pool_dos_narrow();
    test_pool_dos_wide();
    test_pool_blocks();
    test_pool_blocks_full();
    test_pool_limit();
    test_pool_paging();
    test_pool_physical();
    test_pool_program_narrow();
    test_pool_program_wide();
    test_pool_kinds();
    test_pool_end();
    free(vm.segments);
    vm.segments = NULL;
}
