/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * D1MEM: DOS's memory as a DOS box keeps it. The arena chain from the
 * program's own block on, 48h, 49h and 4Ah in sequences under the three fit
 * strategies of 58h, their errors (8 with the largest size in BX, 9 for what
 * is not a block), and the upper memory link. The last case corrupts a free
 * block's header to see error 7, after everything else is written.
 *
 * Blocks are shown where they lie from the first free header after the
 * program's own block ("at"), or under last fit from the end of
 * conventional memory ("top"), so that the lines do not depend on what lies
 * below the program, which differs between a DOS box and another: Windows
 * 95's had DOS's, WIN.COM's, VMM's and its console agent's blocks there.
 */
#include "kit.h"

const char dos_name[] = "D1MEM";

#define MEMORY_TOP 0xA000U

static WORD psp;
/* The first free header after the program's own block, once the startup shrank it. */
static WORD base;
/* Whether 48h's blocks come from the top: shown from there. */
static int from_top;

static void segment_at(const char *key, WORD segment)
{
    if (from_top) {
        dos_hex("top", (WORD) (MEMORY_TOP - segment), 4);
    } else {
        dos_hex(key, (WORD) (segment - base), 4);
    }
}

static void owner_of(WORD owner)
{
    if (owner == psp) {
        dos_text("owner", "psp");
    } else if (owner == 0) {
        dos_text("owner", "free");
    } else {
        dos_hex("owner_at", (WORD) (owner - base), 4);
    }
}

/* The chain from the List of Lists' first block: below the program only whether it is there. */
static void walk(const char *tag)
{
    DosRegs regs;
    WORD block;
    int count = 0;

    dos_regs(&regs, 0x5200);
    regs.es = 0;
    dos_int(0x21, &regs);
    block = dos_peekw(regs.es, (WORD) (regs.bx - 2));
    dos_line(tag);
    dos_hex("lol_seg", regs.es, 4);
    dos_hex("lol_off", regs.bx, 4);
    dos_dec("first_below_psp", block < psp);
    dos_flush();
    while (count < 48) {
        BYTE type = dos_peek(block, 0);
        WORD owner = dos_peekw(block, 1);
        WORD size = dos_peekw(block, 3);

        if (block == (WORD) (psp - 1)) {
            dos_line(tag);
            dos_text("own", "1");
            dos_hex("type", type, 2);
            owner_of(owner);
            dos_flush();
        } else if (block > psp) {
            dos_line(tag);
            dos_hex("at", (WORD) (block - base), 4);
            dos_hex("type", type, 2);
            owner_of(owner);
            if (type == 'Z' && (DWORD) block + 1 + size == MEMORY_TOP) {
                dos_text("size", "top");
            } else {
                dos_hex("size", size, 4);
            }
            dos_flush();
        }
        if (type != 'M') {
            break;
        }
        block = (WORD) (block + size + 1);
        count++;
    }
}

static WORD allocate(const char *tag, WORD paragraphs)
{
    DosRegs regs;
    int failed;

    dos_regs(&regs, 0x4800);
    regs.bx = paragraphs;
    dos_int(0x21, &regs);
    failed = (regs.flags & DOS_CARRY) != 0;
    dos_line(tag);
    dos_hex("want", paragraphs, 4);
    if (failed) {
        dos_hex("ax", regs.ax, 4);
    } else {
        segment_at("at", regs.ax);
    }
    /* Short of the top: 0 when BX is everything from the first free header on. */
    if (failed && regs.ax == 8) {
        dos_hex("bx_short", (WORD) (MEMORY_TOP - base - 1 - regs.bx), 4);
    } else {
        dos_hex("bx", regs.bx, 4);
    }
    dos_dec("cf", failed);
    dos_flush();

    return failed ? 0 : regs.ax;
}

static void release(const char *tag, WORD segment)
{
    DosRegs regs;
    int failed;

    dos_regs(&regs, 0x4900);
    regs.es = segment;
    dos_int(0x21, &regs);
    failed = (regs.flags & DOS_CARRY) != 0;
    dos_line(tag);
    segment_at("at", segment);
    if (failed) {
        dos_hex("ax", regs.ax, 4);
    } else {
        dos_dec("ax_is_header", regs.ax == (WORD) (segment - 1));
    }
    dos_dec("cf", failed);
    dos_flush();
}

static void resize(const char *tag, WORD segment, WORD paragraphs)
{
    DosRegs regs;
    int failed;

    dos_regs(&regs, 0x4A00);
    regs.es = segment;
    regs.bx = paragraphs;
    dos_int(0x21, &regs);
    failed = (regs.flags & DOS_CARRY) != 0;
    dos_line(tag);
    segment_at("at", segment);
    dos_hex("want", paragraphs, 4);
    if (failed) {
        dos_hex("ax", regs.ax, 4);
    } else {
        dos_dec("ax_is_es", regs.ax == segment);
    }
    dos_hex("bx", regs.bx, 4);
    dos_dec("cf", failed);
    dos_flush();
}

static void strategy(const char *tag, WORD ax, WORD bx)
{
    DosRegs regs;

    dos_regs(&regs, ax);
    regs.bx = bx;
    dos_int(0x21, &regs);
    dos_line(tag);
    dos_hex("ax", regs.ax, 4);
    dos_hex("bx", regs.bx, 4);
    dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
    dos_flush();
}

/* A hole between two blocks, then the 80h-paragraph block each strategy picks. */
static void fits(void)
{
    static const char *tags[3] = {"fit_first", "fit_best", "fit_last"};
    WORD s;

    for (s = 0; s < 3; s++) {
        WORD a;
        WORD b;
        WORD c;
        WORD d;
        WORD e;
        WORD f;

        strategy("5801", 0x5801, s);
        from_top = s == 2;
        a = allocate("fit_a", 0x100);
        b = allocate("fit_b", 0x100);
        c = allocate("fit_c", 0x200);
        d = allocate("fit_d", 0x100);
        release("fit_free_b", b);
        release("fit_free_d", d);
        e = allocate(tags[s], 0x80);
        dos_line(tags[s]);
        dos_dec("in_b", e == b);
        dos_dec("in_d", e == d);
        dos_hex("minus_b", (WORD) (e - b), 4);
        dos_flush();
        f = allocate("fit_big", 0x180);
        if (f != 0) {
            release("fit_free_big", f);
        }
        release("fit_free_e", e);
        release("fit_free_c", c);
        release("fit_free_a", a);
    }
    from_top = 0;
    strategy("5801_back", 0x5801, 0);
}

/*
 * Two holes kept apart by blocks, the larger first: first fit takes the
 * larger, best fit the smaller, last fit the higher. In fits() the second
 * hole joined the free end, so best fit could not be told from first fit.
 */
static void fits_apart(void)
{
    static const char *tags[3] = {"apart_first", "apart_best", "apart_last"};
    WORD s;

    for (s = 0; s < 3; s++) {
        WORD a;
        WORD b;
        WORD c;
        WORD d;
        WORD e;
        WORD f;

        strategy("5801", 0x5801, s);
        from_top = s == 2;
        a = allocate("apart_a", 0x100);
        b = allocate("apart_b", 0x200);
        c = allocate("apart_c", 0x100);
        d = allocate("apart_d", 0x100);
        e = allocate("apart_e", 0x100);
        release("apart_free_b", b);
        release("apart_free_d", d);
        f = allocate(tags[s], 0x80);
        dos_line(tags[s]);
        dos_dec("in_b", f == b);
        dos_dec("in_d", f == d);
        dos_flush();
        release("apart_free_f", f);
        release("apart_free_e", e);
        release("apart_free_c", c);
        release("apart_free_a", a);
    }
    from_top = 0;
    strategy("5801_back", 0x5801, 0);
}

static void resizes(void)
{
    WORD a = allocate("rs_a", 0x100);
    WORD b = allocate("rs_b", 0x100);
    WORD c = allocate("rs_c", 0x100);

    release("rs_free_b", b);
    resize("rs_grow_into_hole", a, 0x180);
    resize("rs_grow_past", a, 0x8000);
    resize("rs_shrink_c", c, 0x40);
    walk("chain_rs");
    release("rs_free_a", a);
    release("rs_free_a_again", a);
    release("rs_free_not_block", (WORD) (c + 1));
    release("rs_free_c", c);
    allocate("rs_zero", 0);
}

static void upper(void)
{
    strategy("5802", 0x5802, 0);
    strategy("5803_link", 0x5803, 1);
    walk("chain_linked");
    strategy("5803_unlink", 0x5803, 0);
    strategy("5802_after", 0x5802, 0);
}

/* The last case: a free block's 'M' made 'X', 48h, then put back. */
static void trashed(void)
{
    WORD a = allocate("tr_a", 0x40);
    WORD b = allocate("tr_b", 0x40);
    WORD header;
    BYTE type;

    if (a == 0 || b == 0) {
        dos_line("tr");
        dos_text("skipped", "no_blocks");
        dos_flush();
        return;
    }
    release("tr_free_a", a);
    header = (WORD) (a - 1);
    type = dos_peek(header, 0);
    dos_poke(header, 0, 'X');
    allocate("tr_alloc", 0x20);
    resize("tr_resize", b, 0x20);
    dos_poke(header, 0, type);
    release("tr_free_b", b);
    walk("chain_end");
}

int dos_main(void)
{
    psp = dos_entry[9];
    base = (WORD) (psp + dos_shrink[1]);
    dos_line("shrink");
    dos_dec("ax_is_psp", dos_shrink[0] == psp);
    dos_dec("cf", dos_shrink[2]);
    dos_flush();
    walk("chain");
    allocate("largest", 0xFFFF);
    strategy("5800", 0x5800, 0);
    fits();
    fits_apart();
    resizes();
    allocate("largest_after", 0xFFFF);
    upper();
    trashed();
    dos_end(0);

    return 0;
}
