/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * DOSHOST's arena chain (dos_memory.c) on the fake backend's memory, case by
 * case as D1MEM met them on Windows 95: the fits, the joins only a walk
 * makes, the resize that fails and keeps its largest size, the errors.
 */
#include "host_test.h"

#include <string.h>

#include "dos_memory.h"
#include "segments.h"
#include "vmhost_fake.h"

#define FIRST 0x1000U
#define OWNER 0x1010U
#define BASE 0x1100U
#define TOP 0xA000U

static VmhostFake fake;
static Vm vm;
static DosMemory memory;

static void lay(uint16_t segment, char kind, uint16_t owner, uint16_t size)
{
    uint8_t *at = &fake.memory[(uint32_t) segment << 4];

    at[0] = (uint8_t) kind;
    at[1] = (uint8_t) owner;
    at[2] = (uint8_t) (owner >> 8);
    at[3] = (uint8_t) size;
    at[4] = (uint8_t) (size >> 8);
}

static uint8_t kind_at(uint16_t segment)
{
    return fake.memory[(uint32_t) segment << 4];
}

static uint16_t word_at(uint16_t segment, uint32_t offset)
{
    uint32_t linear = ((uint32_t) segment << 4) + offset;

    return (uint16_t) (fake.memory[linear] | (fake.memory[linear + 1] << 8));
}

/* The chain DOSHOST's load leaves: the environment, the program shrunk, the rest free. */
static void start(void)
{
    vmhost_fake_start(&vm, &fake, NULL, 0);
    lay(FIRST, 'M', OWNER, OWNER - FIRST - 2U);
    lay(OWNER - 1U, 'M', OWNER, BASE - OWNER);
    lay(BASE, 'Z', 0, TOP - BASE - 1U);
    host_expect("the list is written", dos_memory_start(&vm, &memory, FIRST));
}

static uint16_t call(uint16_t ax, uint16_t bx, uint16_t es, bool *carry_out)
{
    GuestRegs regs;

    memset(&regs, 0, sizeof(regs));
    regs.eax = 0x12340000U | ax;
    regs.ebx = 0x56780000U | bx;
    regs.es = es;
    host_expect("the call is the memory's", dos_memory_call(&vm, &memory, OWNER, &regs));
    host_expect_u32("the high words stay", regs.eax >> 16, 0x1234);
    *carry_out = (regs.eflags & 1U) != 0;
    if (*carry_out && (regs.eax & 0xFFFFU) == 8U) {
        return (uint16_t) (regs.ebx & 0xFFFFU);
    }

    return (uint16_t) (regs.eax & 0xFFFFU);
}

static uint16_t take(uint16_t paragraphs)
{
    bool carry;
    uint16_t block = call(0x4800, paragraphs, 0, &carry);

    host_expect("48h succeeds", !carry);

    return block;
}

static void give(uint16_t block)
{
    bool carry;

    host_expect_u32("49h answers the header", call(0x4900, 0, block, &carry), block - 1U);
    host_expect("49h succeeds", !carry);
}

static void set_fit(uint16_t fit)
{
    bool carry;

    (void) call(0x5801, fit, 0, &carry);
    host_expect("5801h takes the fit", !carry);
}

static void test_list_and_largest(void)
{
    GuestRegs regs;
    bool carry;

    start();
    memset(&regs, 0, sizeof(regs));
    regs.eax = 0x5200;
    host_expect("52h is the memory's", dos_memory_call(&vm, &memory, OWNER, &regs));
    host_expect_u32("52h's segment", regs.es, DOS_LIST_SEGMENT);
    host_expect_u32("52h's offset", regs.ebx & 0xFFFFU, DOS_LIST_OFFSET);
    host_expect_u32("the first header before the list",
                    word_at(DOS_LIST_SEGMENT, DOS_LIST_OFFSET - 2U), FIRST);
    host_expect_u32("the first device: NUL, a character device",
                    word_at(DOS_LIST_SEGMENT, DOS_LIST_OFFSET + 0x22U + 4U), 0x8004);
    host_expect_u32("its name", word_at(DOS_LIST_SEGMENT, DOS_LIST_OFFSET + 0x22U + 10U),
                    'N' | ('U' << 8));
    host_expect_u32("and no other after it", word_at(DOS_LIST_SEGMENT, DOS_LIST_OFFSET + 0x22U),
                    0xFFFF);
    host_expect_u32("no header of upper memory", word_at(DOS_LIST_SEGMENT, DOS_LIST_OFFSET + 0x66U),
                    0xFFFF);
    host_expect("the extended memory said", dos_memory_extended(&vm, 64384));
    host_expect_u32("in kilobytes", word_at(DOS_LIST_SEGMENT, DOS_LIST_OFFSET + 0x45U), 64384);
    host_expect("more than a word holds", dos_memory_extended(&vm, 0x20000));
    host_expect_u32("is as many as it holds", word_at(DOS_LIST_SEGMENT, DOS_LIST_OFFSET + 0x45U),
                    0xFFFF);
    host_expect_u32("48h FFFFh answers the largest", call(0x4800, 0xFFFF, 0, &carry),
                    TOP - BASE - 1U);
    host_expect("48h FFFFh fails", carry);
    host_expect_u32("5800h reads first fit", call(0x5800, 0, 0, &carry), 0);
    (void) call(0x5801, 3, 0, &carry);
    host_expect("5801h refuses fit 3", carry);
    host_expect_u32("5802h: nothing linked", call(0x5802, 0, 0, &carry) & 0xFFU, 0);
    (void) call(0x5803, 1, 0, &carry);
    host_expect("5803h: no upper memory to link", carry);
}

/* D1MEM's fits: holes b and d, d's joining the free end, then 80h and 180h paragraphs. */
static void test_fits(void)
{
    static const uint16_t expected[3][2] = {
        {BASE + 0x102U, BASE + 0x404U}, {BASE + 0x102U, BASE + 0x404U}, {0x9E7FU, 0x9A7DU}};

    start();
    for (uint16_t fit = 0; fit < 3; fit++) {
        set_fit(fit);
        uint16_t a = take(0x100);
        uint16_t b = take(0x100);
        uint16_t c = take(0x200);
        uint16_t d = take(0x100);

        if (fit == 2) {
            host_expect_u32("last fit takes from the top", a, 0x9F00);
            host_expect_u32("then below it", d, 0x9AFD);
        } else {
            host_expect_u32("a after the program", a, BASE + 1U);
            host_expect_u32("d after c", d, BASE + 0x404U);
        }
        give(b);
        give(d);
        host_expect("freeing does not join", kind_at((uint16_t) (d - 1U)) == 'M');

        uint16_t e = take(0x80);
        uint16_t f = take(0x180);

        host_expect_u32("80h's place", e, expected[fit][0]);
        host_expect_u32("180h's place", f, expected[fit][1]);
        give(f);
        give(e);
        give(c);
        give(a);
    }
    set_fit(0);
}

/* Two holes kept apart, the larger first: each fit takes another. */
static void test_fits_apart(void)
{
    static const uint16_t expected[3] = {BASE + 0x102U, BASE + 0x404U, 0x9E7FU};

    start();
    for (uint16_t fit = 0; fit < 3; fit++) {
        set_fit(fit);
        uint16_t a = take(0x100);
        uint16_t b = take(0x200);
        uint16_t c = take(0x100);
        uint16_t d = take(0x100);
        uint16_t e = take(0x100);

        give(b);
        give(d);

        uint16_t f = take(0x80);

        host_expect_u32("the fit's hole", f, expected[fit]);
        give(f);
        give(e);
        give(c);
        give(a);
    }
    set_fit(0);
}

static void test_resizes(void)
{
    bool carry;

    start();
    uint16_t a = take(0x100);
    uint16_t b = take(0x100);
    uint16_t c = take(0x100);

    give(b);
    host_expect_u32("4Ah grows into the hole", call(0x4A00, 0x180, a, &carry), a);
    host_expect("4Ah succeeds", !carry);
    host_expect_u32("the rest is free after it", word_at((uint16_t) (a + 0x180U), 1), 0);
    host_expect_u32("4Ah past the hole answers its largest", call(0x4A00, 0x8000, a, &carry),
                    0x201);
    host_expect("and fails", carry);
    host_expect_u32("the block stays that large", word_at((uint16_t) (a - 1U), 3), 0x201);
    host_expect_u32("4Ah shrinks c", call(0x4A00, 0x40, c, &carry), c);
    host_expect_u32("c's rest joins the free end", kind_at((uint16_t) (c + 0x40U)), 'Z');
    host_expect_u32("the free end reaches the top",
                    (uint32_t) c + 0x40U + 1U + word_at((uint16_t) (c + 0x40U), 3), TOP);
    give(a);
    give(a);
    host_expect_u32("49h on what is not a block", call(0x4900, 0, (uint16_t) (c + 1U), &carry), 9);
    host_expect("fails", carry);
    give(c);
    host_expect_u32("48h of nothing gives a block", take(0), BASE + 1U);
    host_expect_u32("of size 0", word_at(BASE, 3), 0);
}

static void test_broken(void)
{
    bool carry;

    start();
    take(0);
    uint16_t a = take(0x40);
    uint16_t b = take(0x40);

    give(a);
    fake.memory[(uint32_t) (a - 1U) << 4] = 'X';
    host_expect_u32("48h over a broken header", call(0x4800, 0x20, 0, &carry), 7);
    host_expect("fails", carry);
    host_expect_u32("4Ah on a whole block still works", call(0x4A00, 0x20, b, &carry), b);
    host_expect("succeeds", !carry);
    fake.memory[(uint32_t) (a - 1U) << 4] = 'M';
    give(b);
    host_expect("b's rest is the free end", kind_at((uint16_t) (b + 0x20U)) == 'Z');
}

/* A DPMI client's 0100h to 0102h, asked from protected mode: the chain is where it was. */
static void test_client(void)
{
    static CpuSegments segments;
    uint16_t block = 0;
    uint16_t largest = 0;
    uint16_t error = 0;

    start();
    memset(&segments, 0, sizeof(segments));
    cpu_segments_start(&vm, &segments);
    vm.low = true;
    host_expect("a block",
                dos_memory_allocate(&vm, &memory, OWNER, 0x100, &block, &largest, &error));
    host_expect_u32("the first free paragraph", block, BASE + 1U);
    host_expect_u32("its header's owner", word_at((uint16_t) (block - 1U), 1), OWNER);
    host_expect("grown", dos_memory_resize(&vm, block, 0x200, &largest, &error));
    host_expect_u32("in its header", word_at((uint16_t) (block - 1U), 3), 0x200);
    host_expect("given back", dos_memory_release(&vm, block));
    host_expect_u32("nobody's again", word_at((uint16_t) (block - 1U), 1), 0);
}

void test_vmhost_memory(void)
{
    test_list_and_largest();
    test_fits();
    test_fits_apart();
    test_resizes();
    test_broken();
    test_client();
}
