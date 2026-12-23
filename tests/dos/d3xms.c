/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * D3XMS in the tree (ADR-335): D3's probe of the extended memory driver, as
 * Windows 95's DOS box answered it: the amounts, blocks and their handles,
 * locks, moves, resizes, the A20 line, upper memory, the calls with 32-bit
 * sizes and the functions there are not.
 *
 *   /K:abc...        only the parts named: u upper memory, q the high memory
 *                    area asked for, f a handle freed and locks, m moves, b
 *                    moves past a block and from a freed one, r resizes, s
 *                    sizes 0 and FFFFh KB, n every handle, a the A20 line, x
 *                    XMS 3.00's own calls, z functions there are not
 *   /W:1             whether memory wraps at the megabyte is told too, read
 *                    through FFFF:0500, where DOSHOST has no memory
 *
 * What D3 also tried and is left out: 02h, which gives DOS's own memory away
 * and hung Windows 95, and handles nobody was given.
 */
#include "kit.h"

const char dos_name[] = "D3XMS";

/* What BX holds going into a call that takes nothing there. */
#define UNUSED_BX 0x5AC3U
#define HANDLES 256
#define COPY 256
#define PARTS 32

typedef struct
{
    DWORD eax, ebx, ecx, edx, esi;
} XmsRegs;

/* 0Bh's block. */
typedef struct
{
    DWORD length;
    WORD from;
    DWORD from_at;
    WORD to;
    DWORD to_at;
} XmsMove;

extern DWORD xms_where;
#pragma aux xms_where "xms_where_"
void xms_all(XmsRegs *regs);

static WORD handles[HANDLES];
static BYTE pattern[COPY];
static BYTE back[COPY];
static char wanted[PARTS];
static int wrap;

static void go(BYTE function, DWORD ebx, DWORD edx, XmsRegs *regs)
{
    regs->eax = (DWORD) function << 8;
    regs->ebx = ebx;
    regs->ecx = 0;
    regs->edx = edx;
    regs->esi = 0;
    xms_all(regs);
}

/* A call and its line: AX is 1 when it went well, BL the error when it did not. */
static int xms(BYTE function, const char *what, DWORD ebx, DWORD edx, XmsRegs *regs)
{
    go(function, ebx, edx, regs);
    dos_line("xms");
    dos_hex("fn", function, 2);
    dos_text("of", what);
    dos_hex("ax", (WORD) regs->eax, 4);
    dos_hex("bl", (BYTE) regs->ebx, 2);
    dos_flush();

    return (WORD) regs->eax == 1;
}

static void amounts(const char *when)
{
    XmsRegs regs;

    go(0x08, UNUSED_BX, 0, &regs);
    dos_line("free_08");
    dos_text("when", when);
    dos_hex("bl", (BYTE) regs.ebx, 2);
    dos_dec("some", (WORD) regs.eax != 0);
    dos_flush();
    go(0x88, UNUSED_BX, 0, &regs);
    dos_line("free_88");
    dos_text("when", when);
    dos_hex("bl", (BYTE) regs.ebx, 2);
    dos_dec("some", regs.eax != 0);
    dos_flush();
}

/* Whether FFFF:0500 is 0000:04F0 again, the words left to programs: what the line A20 really does. */
static int wraps(void)
{
    WORD kept = dos_peekw(0, 0x4F0);
    int same;

    dos_pokew(0, 0x4F0, 0x1234);
    same = dos_peekw(0xFFFF, 0x500) == 0x1234;
    dos_pokew(0, 0x4F0, 0xEDCB);
    same = same && dos_peekw(0xFFFF, 0x500) == 0xEDCB;
    dos_pokew(0, 0x4F0, kept);

    return same;
}

static void a20_state(const char *when)
{
    XmsRegs regs;

    go(0x07, UNUSED_BX, 0, &regs);
    dos_line("a20");
    dos_text("when", when);
    dos_hex("ax", (WORD) regs.eax, 4);
    dos_hex("bl", (BYTE) regs.ebx, 2);
    if (wrap) {
        dos_dec("wraps", wraps());
    }
    dos_flush();
}

static void a20(void)
{
    XmsRegs regs;

    a20_state("at_start");
    xms(0x05, "local_on", UNUSED_BX, 0, &regs);
    a20_state("local_on");
    xms(0x05, "local_on_2", UNUSED_BX, 0, &regs);
    xms(0x06, "local_off", UNUSED_BX, 0, &regs);
    a20_state("local_off_1_of_2");
    xms(0x06, "local_off_2", UNUSED_BX, 0, &regs);
    a20_state("local_off_2_of_2");
    xms(0x06, "local_off_3", UNUSED_BX, 0, &regs);
    a20_state("local_off_3_of_2");
    xms(0x03, "global_on", UNUSED_BX, 0, &regs);
    a20_state("global_on");
    xms(0x04, "global_off", UNUSED_BX, 0, &regs);
    a20_state("global_off");
    xms(0x04, "global_off_2", UNUSED_BX, 0, &regs);
    a20_state("global_off_2");
}

/* As a program first asks: whether DOS, which lives there, counts as its owner. */
static void hma_first(void)
{
    XmsRegs regs;

    if (xms(0x01, "request_first", UNUSED_BX, 0xFFFF, &regs)) {
        xms(0x02, "release_first", UNUSED_BX, 0, &regs);
    }
}

/* 0Eh and 8Eh over one handle: its size, and its locks. */
static void info(const char *what, WORD handle)
{
    XmsRegs regs;

    go(0x0E, UNUSED_BX, handle, &regs);
    dos_line("info_0e");
    dos_text("of", what);
    dos_hex("ax", (WORD) regs.eax, 4);
    if ((WORD) regs.eax == 1) {
        dos_dec("locks", (long) (BYTE) (regs.ebx >> 8));
        dos_dec("kb", (long) (WORD) regs.edx);
    } else {
        dos_hex("bl", (BYTE) regs.ebx, 2);
    }
    dos_flush();
    go(0x8E, UNUSED_BX, handle, &regs);
    dos_line("info_8e");
    dos_text("of", what);
    dos_hex("ax", (WORD) regs.eax, 4);
    if ((WORD) regs.eax == 1) {
        dos_dec("locks", (long) (BYTE) (regs.ebx >> 8));
        dos_hex("edx", regs.edx, 8);
    } else {
        dos_hex("bl", (BYTE) regs.ebx, 2);
    }
    dos_flush();
}

static int move(const char *what, DWORD length, WORD from, DWORD from_at, WORD to, DWORD to_at)
{
    static XmsMove block;
    XmsRegs regs;

    block.length = length;
    block.from = from;
    block.from_at = from_at;
    block.to = to;
    block.to_at = to_at;
    regs.eax = 0x0B00;
    regs.ebx = UNUSED_BX;
    regs.ecx = 0;
    regs.edx = 0;
    regs.esi = (WORD) &block;
    xms_all(&regs);
    dos_line("move");
    dos_text("of", what);
    dos_hex("ax", (WORD) regs.eax, 4);
    dos_hex("bl", (BYTE) regs.ebx, 2);
    dos_flush();

    return (WORD) regs.eax == 1;
}

static DWORD here(const BYTE *at)
{
    return ((DWORD) dos_ds() << 16) | (WORD) at;
}

/* What came back into back[] beside what went out: how many of the first @p count are right. */
static void compare(const char *what, WORD count)
{
    WORD right = 0;
    WORD i;

    for (i = 0; i < count; i++) {
        if (back[i] == pattern[i]) {
            right++;
        }
        back[i] = 0;
    }
    dos_line("moved");
    dos_text("of", what);
    dos_dec("bytes", count);
    dos_dec("right", right);
    dos_flush();
}

static void moves(WORD handle)
{
    WORD i;

    for (i = 0; i < COPY; i++) {
        pattern[i] = (BYTE) (i * 7 + 3);
        back[i] = 0;
    }
    move("out", COPY, 0, here(pattern), handle, 0x1000);
    move("in", COPY, handle, 0x1000, 0, here(back));
    compare("in", COPY);
    move("conventional", COPY, 0, here(pattern), 0, here(back));
    compare("conventional", COPY);
    /* The block's last bytes, and one past them: it is 64 KB. */
    move("last_bytes", 16, 0, here(pattern), handle, 0xFFF0UL);
    move("odd_length", 15, 0, here(pattern), handle, 0);
    move("odd_address", 16, 0, here(pattern) + 1, handle, 1);
    move("length_0", 0, 0, here(pattern), handle, 0);
    /* Over itself, both ways: 32 bytes moved up by 16, then down by 16. */
    move("lay", COPY, 0, here(pattern), handle, 0);
    move("overlap_up", 32, handle, 0, handle, 16);
    move("lay", COPY, 0, here(pattern), handle, 0);
    move("overlap_down", 32, handle, 16, handle, 0);
}

/* What a driver that trusts its caller would write through: each line on the disk before the next. */
static void bad_moves(void)
{
    XmsRegs regs;
    WORD handle;
    WORD freed;

    if (!xms(0x09, "freed", UNUSED_BX, 16, &regs)) {
        return;
    }
    freed = (WORD) regs.edx;
    xms(0x0A, "freed", UNUSED_BX, freed, &regs);
    if (!xms(0x09, "64_kb", UNUSED_BX, 64, &regs)) {
        return;
    }
    handle = (WORD) regs.edx;
    move("from_freed", 16, freed, 0, 0, here(back));
    move("from_bad_offset", 16, handle, 0x20000UL, 0, here(back));
    move("past_end", 18, 0, here(pattern), handle, 0xFFF0UL);
    move("to_bad_offset", 16, 0, here(pattern), handle, 0x20000UL);
    xms(0x0A, "free", UNUSED_BX, handle, &regs);
}

static void sizes(void)
{
    XmsRegs regs;
    WORD handle;

    if (xms(0x09, "0_kb", UNUSED_BX, 0, &regs)) {
        handle = (WORD) regs.edx;
        info("0_kb", handle);
        xms(0x0C, "lock_0_kb", UNUSED_BX, handle, &regs);
        xms(0x0D, "unlock_0_kb", UNUSED_BX, handle, &regs);
        xms(0x0A, "free_0_kb", UNUSED_BX, handle, &regs);
    }
    if (xms(0x09, "ffff_kb", UNUSED_BX, 0xFFFF, &regs)) {
        handle = (WORD) regs.edx;
        info("ffff_kb", handle);
            xms(0x0A, "ffff_kb", UNUSED_BX, handle, &regs);
    }
}

static void locks(void)
{
    XmsRegs regs;
    WORD handle;
    WORD freed;
    DWORD address;

    if (!xms(0x09, "freed", UNUSED_BX, 16, &regs)) {
        return;
    }
    freed = (WORD) regs.edx;
    xms(0x0A, "freed", UNUSED_BX, freed, &regs);
    xms(0x0A, "freed_again", UNUSED_BX, freed, &regs);
    info("freed", freed);
    if (!xms(0x09, "64_kb", UNUSED_BX, 64, &regs)) {
        return;
    }
    handle = (WORD) regs.edx;
    info("64_kb", handle);
    xms(0x0D, "unlock_unlocked", UNUSED_BX, handle, &regs);
    if (xms(0x0C, "lock", UNUSED_BX, handle, &regs)) {
        address = ((DWORD) (WORD) regs.edx << 16) | (WORD) regs.ebx;
        dos_line("locked_at");
        dos_hex("page_offset", address & 0xFFF, 3);
        dos_dec("above_hma", address >= 0x110000UL);
        dos_flush();
    }
    xms(0x0C, "lock_2", UNUSED_BX, handle, &regs);
    info("locked_twice", handle);
    xms(0x0A, "free_locked", UNUSED_BX, handle, &regs);
    xms(0x0F, "resize_locked", 128, handle, &regs);
    xms(0x0D, "unlock", UNUSED_BX, handle, &regs);
    xms(0x0D, "unlock_2", UNUSED_BX, handle, &regs);
    xms(0x0D, "unlock_3", UNUSED_BX, handle, &regs);
    xms(0x0A, "free", UNUSED_BX, handle, &regs);
}

static void good_moves(void)
{
    XmsRegs regs;
    WORD handle;

    if (xms(0x09, "64_kb", UNUSED_BX, 64, &regs)) {
        handle = (WORD) regs.edx;
        moves(handle);
        xms(0x0A, "free", UNUSED_BX, handle, &regs);
    }
}

static void resizes(void)
{
    XmsRegs regs;
    WORD handle;
    WORD i;

    if (!xms(0x09, "64_kb", UNUSED_BX, 64, &regs)) {
        return;
    }
    handle = (WORD) regs.edx;
    for (i = 0; i < COPY; i++) {
        pattern[i] = (BYTE) (i * 5 + 1);
        back[i] = 0;
    }
    /* Larger, then smaller: what it held is still there. */
    move("lay", COPY, 0, here(pattern), handle, 0x1000);
    xms(0x0F, "resize_1024", 1024, handle, &regs);
    info("resized", handle);
    move("in", COPY, handle, 0x1000, 0, here(back));
    compare("after_larger", COPY);
    xms(0x0F, "resize_8", 8, handle, &regs);
    move("in", COPY, handle, 0x1000, 0, here(back));
    compare("after_smaller", COPY);
    xms(0x0F, "resize_0", 0, handle, &regs);
    xms(0x0F, "resize_ffff", 0xFFFF, handle, &regs);
    xms(0x0A, "free", UNUSED_BX, handle, &regs);
}

/* XMS 3.00's own: 32-bit sizes. */
static void large(void)
{
    XmsRegs regs;
    WORD handle;

    if (xms(0x89, "64_kb", UNUSED_BX, 64, &regs)) {
        handle = (WORD) regs.edx;
        info("by_89", handle);
        xms(0x8F, "resize_128", 128, handle, &regs);
        info("by_8f", handle);
        xms(0x0A, "free_by_89", UNUSED_BX, handle, &regs);
    }
    xms(0x89, "too_much", UNUSED_BX, 0x00400000UL, &regs);
}

/* Handles until there are none. */
static void every_handle(void)
{
    XmsRegs regs;
    WORD count = 0;
    WORD i;

    while (count < HANDLES) {
        go(0x09, UNUSED_BX, 0, &regs);
        if ((WORD) regs.eax != 1) {
            break;
        }
        handles[count++] = (WORD) regs.edx;
    }
    dos_line("handles");
    dos_dec("ended", count < HANDLES);
    if (count < HANDLES) {
        dos_hex("bl", (BYTE) regs.ebx, 2);
    }
    dos_flush();
    for (i = 0; i < count; i++) {
        go(0x0A, UNUSED_BX, handles[i], &regs);
    }
}

static void upper(void)
{
    XmsRegs regs;

    xms(0x10, "umb_ffff", UNUSED_BX, 0xFFFF, &regs);
    if (xms(0x10, "umb_1", UNUSED_BX, 1, &regs)) {
        xms(0x11, "umb_free", UNUSED_BX, (WORD) regs.ebx, &regs);
    }
    xms(0x11, "umb_free_1234", UNUSED_BX, 0x1234, &regs);
    xms(0x12, "umb_resize_1234", 16, 0x1234, &regs);
}

static void run_part(char part)
{
    XmsRegs regs;

    switch (part) {
    case 'q':
        hma_first();
        break;
    case 'a':
        a20();
        break;
    case 's':
        sizes();
        break;
    case 'f':
        locks();
        break;
    case 'm':
        good_moves();
        break;
    case 'b':
        bad_moves();
        break;
    case 'r':
        resizes();
        break;
    case 'x':
        large();
        break;
    case 'n':
        every_handle();
        break;
    case 'u':
        upper();
        break;
    case 'z':
        xms(0x13, "no_function", UNUSED_BX, 0, &regs);
        xms(0x7F, "no_function", UNUSED_BX, 0, &regs);
        xms(0x8A, "no_function", UNUSED_BX, 0, &regs);
        xms(0xFF, "no_function", UNUSED_BX, 0, &regs);
        break;
    default:
        break;
    }
}

/* The parts of /K:, kept before the first line, whose own option takes the same place. */
static const char *parts(void)
{
    const char *given = dos_option('K');
    int i;

    if (given == 0) {
        return "uqfmbrsnaxz";
    }
    for (i = 0; given[i] != '\0' && i < PARTS - 1; i++) {
        wanted[i] = given[i];
    }

    return wanted;
}

int dos_main(void)
{
    DosRegs found;
    XmsRegs regs;
    const char *part = parts();

    wrap = dos_option('W') != 0;
    dos_regs(&found, 0x4300);
    dos_int(0x2F, &found);
    dos_line("installed");
    dos_hex("al", found.ax & 0xFFU, 2);
    dos_flush();
    if ((found.ax & 0xFFU) != 0x80U) {
        dos_end(0);
        return 1;
    }
    dos_regs(&found, 0x4310);
    dos_int(0x2F, &found);
    xms_where = ((DWORD) found.es << 16) | found.bx;
    go(0x00, UNUSED_BX, 0, &regs);
    dos_line("version");
    dos_hex("ax", (WORD) regs.eax, 4);
    dos_hex("dx", (WORD) regs.edx, 4);
    dos_flush();
    amounts("at_start");
    while (*part > ' ') {
        run_part((char) (*part++ | 0x20));
    }
    amounts("at_end");
    dos_end(0);

    return 0;
}
