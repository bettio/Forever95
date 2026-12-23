/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The extended memory driver (ADR-335) held to what Windows 95's DOS box
 * answered D3XMS: the version, the amounts as it says them and under a PIF's
 * limits, 43 handles, blocks of nothing, locks refused, each error a move
 * can end with, a move's ends in either memory and overlapping, a block that
 * keeps its bytes when it grows, the A20 line's count, and the calls there
 * are not.
 */
#include <string.h>

#include "host_test.h"
#include "vmhost_fake.h"
#include "xms.h"

/* What BX holds going into a call, whose high half and BH are to come back. */
#define XMS_BX 0xA5A5C3C3U
#define XMS_DATA_SEGMENT 0x2000U
#define XMS_REQUEST 0x0100U
#define XMS_BUFFER 0x1000U
#define XMS_ARENA_KB (VMHOST_FAKE_ARENA_SIZE / 1024U)

static Vm vm;
static VmhostFake fake;
static DosXms xms;

static void xms_begin(uint32_t limit)
{
    vmhost_fake_start(&vm, &fake, NULL, 0);
    xms_start(&xms, limit);
}

static GuestRegs xms_made(uint8_t function, uint32_t ebx, uint32_t edx)
{
    GuestRegs regs;

    memset(&regs, 0, sizeof(regs));
    regs.eax = 0x77770000U | ((uint32_t) function << 8);
    regs.ebx = ebx;
    regs.ecx = 0x88889999U;
    regs.edx = edx;
    regs.esi = XMS_REQUEST;
    regs.ds = XMS_DATA_SEGMENT;
    xms_call(&xms, &vm, &regs);

    return regs;
}

/* A call that did it: AX 1, BL 0. */
static GuestRegs xms_good(const char *what, uint8_t function, uint32_t ebx, uint32_t edx)
{
    GuestRegs regs = xms_made(function, ebx, edx);

    host_expect_u32(what, regs.eax & 0xFFFFU, 1);
    host_expect_u32("no error", regs.ebx & 0xFFU, 0);

    return regs;
}

static void xms_refused(const char *what, uint8_t function, uint32_t ebx, uint32_t edx,
                        uint8_t error)
{
    GuestRegs regs = xms_made(function, ebx, edx);

    host_expect_u32(what, regs.eax & 0xFFFFU, 0);
    host_expect_u32("its error", regs.ebx & 0xFFU, error);
    host_expect_u32("DX as it was", regs.edx, edx);
}

static uint16_t xms_block(uint32_t kilobytes)
{
    return (uint16_t) xms_good("a block", 0x09, XMS_BX, kilobytes).edx;
}

/* 0Bh with a request laid at DS:SI. */
static GuestRegs xms_move(uint32_t length, uint16_t from, uint32_t from_at, uint16_t to,
                          uint32_t to_at)
{
    uint16_t words[8] = {(uint16_t) length,  (uint16_t) (length >> 16),  from,
                         (uint16_t) from_at, (uint16_t) (from_at >> 16), to,
                         (uint16_t) to_at,   (uint16_t) (to_at >> 16)};

    for (uint32_t i = 0; i < 8; i++) {
        host_expect("the request laid",
                    cpu_write16(&vm, XMS_DATA_SEGMENT, XMS_REQUEST + 2U * i, words[i]));
    }

    return xms_made(0x0B, XMS_BX, 0x1234);
}

static void xms_moved(const char *what, uint32_t length, uint16_t from, uint32_t from_at,
                      uint16_t to, uint32_t to_at)
{
    GuestRegs regs = xms_move(length, from, from_at, to, to_at);

    host_expect_u32(what, regs.eax & 0xFFFFU, 1);
    host_expect_u32("BX left alone", regs.ebx, XMS_BX);
}

static void xms_not_moved(uint8_t error, const char *what, uint32_t length, uint16_t from,
                          uint32_t from_at, uint16_t to, uint32_t to_at)
{
    GuestRegs regs = xms_move(length, from, from_at, to, to_at);

    host_expect_u32(what, regs.eax & 0xFFFFU, 0);
    host_expect_u32("its error", regs.ebx & 0xFFU, error);
}

static uint32_t xms_far(uint32_t offset)
{
    return (XMS_DATA_SEGMENT << 16) | offset;
}

static uint8_t xms_byte(uint32_t at)
{
    return (uint8_t) (at * 7U + (at >> 8) * 13U + 1U);
}

static void xms_fill(uint32_t count)
{
    for (uint32_t i = 0; i < count; i++) {
        fake.memory[(XMS_DATA_SEGMENT << 4) + XMS_BUFFER + i] = xms_byte(i);
    }
}

/* Whether @p count bytes of the block's, from @p at, are the pattern's from @p first. */
static bool xms_holds(uint16_t handle, uint32_t at, uint32_t first, uint32_t count)
{
    const uint8_t *bytes = &fake.memory[(XMS_DATA_SEGMENT << 4) + XMS_BUFFER + 0x8000U];

    memset(&fake.memory[(XMS_DATA_SEGMENT << 4) + XMS_BUFFER + 0x8000U], 0, count);
    xms_moved("read back", count, handle, at, 0, xms_far(XMS_BUFFER + 0x8000U));
    for (uint32_t i = 0; i < count; i++) {
        if (bytes[i] != xms_byte(first + i)) {
            return false;
        }
    }

    return true;
}

static void test_xms_version(void)
{
    GuestRegs regs;

    xms_begin(XMS_NO_LIMIT);
    regs = xms_made(0x00, XMS_BX, 0);
    host_expect_u32("XMS 3.00", regs.eax & 0xFFFFU, 0x0300);
    host_expect_u32("the driver's 3.95", regs.ebx & 0xFFFFU, 0x035F);
    host_expect_u32("a high memory area", regs.edx & 0xFFFFU, 1);
    host_expect_u32("the upper halves kept", regs.eax >> 16, 0x7777);
    xms_refused("which is DOS's", 0x01, XMS_BX, 0xFFFF, 0x91);
    xms_refused("no 13h", 0x13, XMS_BX, 0, 0x80);
    xms_refused("no 7Fh", 0x7F, XMS_BX, 0, 0x80);
    xms_refused("no 8Ah", 0x8A, XMS_BX, 0, 0x80);
    xms_refused("no upper memory", 0x10, XMS_BX, 0xFFFF, 0xB1);
    xms_refused("none to free", 0x11, XMS_BX, 0x1234, 0xB2);
    xms_refused("none to resize", 0x12, XMS_BX, 0x1234, 0xB2);
}

static void test_xms_amounts(void)
{
    GuestRegs regs;

    xms_begin(XMS_NO_LIMIT);
    regs = xms_made(0x08, XMS_BX, 0);
    host_expect_u32("08h: the largest said", regs.eax & 0xFFFFU, 2048);
    host_expect_u32("08h: the total", regs.edx & 0xFFFFU, XMS_ARENA_KB);
    host_expect_u32("08h: no error", regs.ebx & 0xFFU, 0);
    regs = xms_made(0x88, XMS_BX, 0);
    host_expect_u32("88h: the largest said", regs.eax, 2048);
    host_expect_u32("88h: the total", regs.edx, XMS_ARENA_KB);
    host_expect_u32("88h: the highest address", regs.ecx, 0x0010EFFF);
    (void) xms_block(XMS_ARENA_KB - 1024U);
    regs = xms_made(0x08, XMS_BX, 0);
    host_expect_u32("the largest is what is left", regs.eax & 0xFFFFU, 1024);
    host_expect_u32("and the total", regs.edx & 0xFFFFU, 1024);
    xms_refused("more than there is", 0x09, XMS_BX, 1025, 0xA0);
    xms_refused("more than 32 bits count", 0x89, XMS_BX, 0x00400000, 0xA0);

    xms_begin(1024);
    regs = xms_made(0x88, XMS_BX, 0);
    host_expect_u32("a PIF's 1024 KB", regs.edx, 1024);
    host_expect_u32("whole in one block", regs.eax, 1024);
    host_expect_u32("the highest address from the limit", regs.ecx, 0x0020FFFF);
    (void) xms_block(1000);
    xms_refused("past the limit", 0x09, XMS_BX, 25, 0xA0);
    (void) xms_block(24);

    xms_begin(4096);
    regs = xms_made(0x88, XMS_BX, 0);
    host_expect_u32("a PIF's 4096 KB", regs.edx, 4096);
    host_expect_u32("the largest said still", regs.eax, 2048);
    host_expect_u32("its highest address", regs.ecx, 0x0050FFFF);

    xms_begin(0);
    regs = xms_made(0x08, XMS_BX, 0);
    host_expect_u32("a PIF's none", regs.eax & 0xFFFFU, 0);
    host_expect_u32("no total", regs.edx & 0xFFFFU, 0);
    host_expect_u32("and no error", regs.ebx & 0xFFU, 0);
    regs = xms_made(0x88, XMS_BX, 0);
    host_expect_u32("the highest address with none", regs.ecx, 0x0010FFFF);
}

static void test_xms_handles(void)
{
    GuestRegs regs;
    uint16_t handle;
    uint16_t other;

    xms_begin(XMS_NO_LIMIT);
    handle = xms_block(0);
    host_expect("a handle is not 0", handle != 0);
    regs = xms_made(0x0E, XMS_BX, handle);
    host_expect_u32("0Eh over nothing", regs.eax & 0xFFFFU, 1);
    host_expect_u32("0 KB", regs.edx & 0xFFFFU, 0);
    (void) xms_good("a block of nothing freed", 0x0A, XMS_BX, handle);
    xms_refused("freed again", 0x0A, XMS_BX, handle, 0xA2);
    xms_refused("0Eh of a freed one", 0x0E, XMS_BX, handle, 0xA2);
    xms_refused("8Eh of a freed one", 0x8E, XMS_BX, handle, 0xA2);
    xms_refused("0Fh of a freed one", 0x0F, 64, handle, 0xA2);
    xms_refused("0Ch of a freed one", 0x0C, XMS_BX, handle, 0xA2);
    xms_refused("0Dh of a freed one", 0x0D, XMS_BX, handle, 0xA2);
    xms_refused("handle 0", 0x0A, XMS_BX, 0, 0xA2);
    xms_refused("a handle nobody was given", 0x0A, XMS_BX, 0xFFFF, 0xA2);

    handle = xms_block(64);
    regs = xms_made(0x0E, XMS_BX, handle);
    host_expect_u32("0Eh", regs.eax & 0xFFFFU, 1);
    host_expect_u32("no locks, 42 handles left", regs.ebx & 0xFFFFU, 42);
    host_expect_u32("64 KB", regs.edx & 0xFFFFU, 64);
    regs = xms_made(0x8E, XMS_BX, handle);
    host_expect_u32("8Eh", regs.eax & 0xFFFFU, 1);
    host_expect_u32("no locks", regs.ebx & 0xFFFFU, 0);
    host_expect_u32("42 handles left", regs.ecx & 0xFFFFU, 42);
    host_expect_u32("64 KB in 32 bits", regs.edx, 64);
    regs = xms_made(0x8E, XMS_BX, 0xABCD0000U | handle);
    host_expect_u32("whatever EDX had above the handle", regs.edx, 64);
    xms_refused("a lock", 0x0C, XMS_BX, handle, 0xAD);
    xms_refused("an unlock", 0x0D, XMS_BX, handle, 0xAA);
    (void) xms_good("freed", 0x0A, XMS_BX, handle);
    host_expect_u32("its memory given back", fake.released, 1);

    handle = xms_block(1);
    for (uint32_t i = 1; i < 43; i++) {
        other = xms_block(1);
        host_expect("each its own", other != handle);
    }
    xms_refused("a forty-fourth", 0x09, XMS_BX, 1, 0xA1);
    (void) xms_good("one freed", 0x0A, XMS_BX, handle);
    host_expect_u32("its handle again", xms_block(1), handle);
}

static void test_xms_moves(void)
{
    uint16_t block;
    uint16_t other;
    uint32_t size = 8192;

    xms_begin(XMS_NO_LIMIT);
    xms_fill(0x7000);
    block = xms_block(64);
    other = xms_block(64);
    xms_moved("into a block", 0x6000, 0, xms_far(XMS_BUFFER), block, 0x100);
    host_expect("what went in", xms_holds(block, 0x100, 0, 0x6000));
    xms_moved("from one to another", 0x6000, block, 0x100, other, 0xA000);
    host_expect("the same there", xms_holds(other, 0xA000, 0, 0x6000));
    xms_moved("a block's last bytes", 2, block, 0x100, block, 0xFFFE);
    host_expect("there", xms_holds(block, 0xFFFE, 0, 2));
    xms_moved("nothing", 0, block, 0, other, 0);
    xms_moved("an odd length to an odd address", 15, block, 0x100, other, 1);
    host_expect("those fifteen", xms_holds(other, 1, 0, 15));

    xms_moved("up over itself", size, block, 0x100, block, 0x102);
    host_expect("whole", xms_holds(block, 0x102, 0, size));
    xms_moved("down over itself", size, block, 0x102, block, 0x100);
    host_expect("whole too", xms_holds(block, 0x100, 0, size));

    xms_not_moved(0xA3, "from no block", 16, 0x7777, 0, other, 0);
    xms_not_moved(0xA5, "to no block", 16, block, 0, 0x7777, 0);
    xms_not_moved(0xA3, "neither", 16, 0x7777, 0, 0x7776, 0);
    xms_not_moved(0xA3, "from past the end", 16, block, 0xFFF1, other, 0);
    xms_not_moved(0xA5, "to past the end", 16, block, 0, other, 0xFFF1);
    xms_moved("nothing, at the very end", 0, block, 0x10000, other, 0x10000);
    xms_not_moved(0xA3, "from the very end", 2, block, 0x10000, other, 0);
    xms_not_moved(0xA5, "to the very end", 2, block, 0, other, 0x10000);
    xms_not_moved(0xA4, "from far past it", 16, block, 0xFFFFFFFF, other, 0);
    xms_not_moved(0xA4, "from an offset outside", 16, block, 0x10001, other, 0);
    xms_not_moved(0xA6, "to an offset outside", 16, block, 0, other, 0x10001);
    xms_not_moved(0xA6, "past the megabyte", 16, block, 0, 0, 0xFFFF0010);
}

static void test_xms_resizes(void)
{
    uint16_t block;
    GuestRegs regs;

    xms_begin(XMS_NO_LIMIT);
    xms_fill(0x7000);
    block = xms_block(16);
    xms_moved("filled", 0x4000, 0, xms_far(XMS_BUFFER), block, 0);
    (void) xms_good("grown", 0x0F, 64, block);
    host_expect("its bytes kept", xms_holds(block, 0, 0, 0x4000));
    host_expect_u32("the old memory given back", fake.released, 1);
    (void) xms_good("shrunk", 0x0F, 4, block);
    host_expect("its first bytes kept", xms_holds(block, 0, 0, 0x1000));
    xms_not_moved(0xA3, "no more than it holds", 0x1001, block, 0, 0, xms_far(XMS_BUFFER));
    (void) xms_good("to nothing", 0x0F, 0, block);
    regs = xms_made(0x8E, XMS_BX, block);
    host_expect_u32("still a handle", regs.eax & 0xFFFFU, 1);
    host_expect_u32("of 0 KB", regs.edx, 0);
    (void) xms_good("8Fh", 0x8F, 128, block);
    host_expect_u32("128 KB", xms_made(0x8E, XMS_BX, block).edx, 128);
    xms_refused("more than there is", 0x8F, XMS_ARENA_KB + 1U, block, 0xA0);
    host_expect_u32("the block as it was", xms_made(0x8E, XMS_BX, block).edx, 128);
}

static uint32_t xms_a20(void)
{
    GuestRegs regs = xms_made(0x07, XMS_BX, 0);

    host_expect_u32("07h: no error", regs.ebx & 0xFFU, 0);

    return regs.eax & 0xFFFFU;
}

/*
 * The order D3XMS called them in, and what 07h said after each. Then what it
 * left out (PROVISIONAL): the global one off that was never on leaves the
 * count alone, and so does closing a line that is closed.
 */
static void test_xms_a20(void)
{
    static const struct
    {
        uint8_t function;
        uint8_t open;
    } steps[] = {{0x05, 1}, {0x05, 1}, {0x06, 1}, {0x06, 1}, {0x06, 0}, {0x03, 1},
                 {0x04, 0}, {0x04, 0}, {0x03, 1}, {0x03, 1}, {0x04, 0}, {0x05, 1},
                 {0x04, 1}, {0x06, 0}, {0x06, 0}, {0x05, 1}, {0x06, 0}};

    xms_begin(XMS_NO_LIMIT);
    host_expect_u32("open at the start", xms_a20(), 1);
    for (uint32_t i = 0; i < sizeof(steps) / sizeof(steps[0]); i++) {
        (void) xms_good("each succeeds", steps[i].function, XMS_BX, 0);
        host_expect_u32("and leaves it", xms_a20(), steps[i].open);
    }
}

void test_vmhost_xms(void)
{
    test_xms_version();
    test_xms_amounts();
    test_xms_handles();
    test_xms_moves();
    test_xms_resizes();
    test_xms_a20();
}
