/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * EXEC: DOS's EXEC, with CHILD.EXE beside it as the program it starts, as
 * D2EXEC measured it on Windows 95. E1 runs the child with the parent's
 * environment, a tail and two file control blocks, after opening one handle
 * the child inherits and one it does not, and reads 4Dh twice. E2 gives the
 * child an environment of its own. E3 lets it stay resident. E4 loads it
 * without running it (4B01h) and gives its memory back. E5 loads it as an
 * overlay (4B03h). E6 names a file that is not there. /S:digits leaves the
 * steps named out. Where a value depends on where things lie in memory, the
 * lines say how it relates to another.
 */
#include "kit.h"

const char dos_name[] = "EXEC";

static char own[80];
static char child[80];
static char tail[64];
static BYTE fcb1[16] = {1, 'F', 'C', 'B', 'O', 'N', 'E', ' ', ' ', 'T', 'X', 'T', 0, 0, 0, 0};
static BYTE fcb2[16] = {0, 'F', 'C', 'B', 'T', 'W', 'O', ' ', ' ', 'D', 'A', 'T', 0, 0, 0, 0};
static WORD block[11];
static WORD psp;
static WORD largest;
static char skipped[8];

static int skip(char step)
{
    int i;

    for (i = 0; skipped[i] != '\0'; i++) {
        if (skipped[i] == step) {
            return 1;
        }
    }

    return 0;
}

/* Its own path, from its environment's end, and the child's beside it. */
static void paths(void)
{
    static const char name[] = "CHILD.EXE";
    WORD env = dos_peekw(psp, 0x2C);
    WORD at = 0;
    WORD n = 0;
    int last = 0;
    int i;

    while (dos_peek(env, at) != 0) {
        while (dos_peek(env, at) != 0) {
            at++;
        }
        at++;
    }
    at = (WORD) (at == 0 ? 4 : at + 3);
    while (n < sizeof(own) - 1) {
        BYTE c = dos_peek(env, (WORD) (at + n));

        if (c == 0) {
            break;
        }
        own[n++] = (char) c;
    }
    own[n] = '\0';
    for (i = 0; own[i] != '\0'; i++) {
        child[i] = own[i];
        if (own[i] == '\\' || own[i] == ':') {
            last = i + 1;
        }
    }
    for (i = 0; name[i] != '\0'; i++) {
        child[last + i] = name[i];
    }
    child[last + i] = '\0';
}

static char hex_digit(WORD value)
{
    return (char) (value < 10 ? '0' + value : 'A' + value - 10);
}

/* The tail " /P:pppp x": the parent's PSP, for the child to check its own record, and a letter. */
static void make_tail(char letter)
{
    int n = 1;
    int shift;

    tail[n++] = ' ';
    tail[n++] = '/';
    tail[n++] = 'P';
    tail[n++] = ':';
    for (shift = 12; shift >= 0; shift -= 4) {
        tail[n++] = hex_digit((WORD) ((psp >> shift) & 0xFU));
    }
    tail[n++] = ' ';
    tail[n++] = letter;
    tail[0] = (char) (n - 1);
    tail[n] = '\r';
}

static WORD free_now(void)
{
    DosRegs regs;

    dos_regs(&regs, 0x4800);
    regs.bx = 0xFFFF;
    dos_int(0x21, &regs);

    return regs.bx;
}

/* The largest free block and the current PSP, against what they were before any child ran. */
static void show_free(const char *tag)
{
    DosRegs regs;
    WORD now = free_now();

    dos_regs(&regs, 0x6200);
    dos_int(0x21, &regs);
    dos_line(tag);
    dos_dec("all_back", now == largest);
    dos_dec("less", now < largest);
    dos_dec("psp_is_own", regs.bx == psp);
    dos_flush();
}

static void wait_code(const char *tag)
{
    DosRegs regs;

    dos_regs(&regs, 0x4D00);
    dos_int(0x21, &regs);
    dos_line(tag);
    dos_hex("first", regs.ax, 4);
    dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
    dos_regs(&regs, 0x4D00);
    dos_int(0x21, &regs);
    dos_hex("second", regs.ax, 4);
    dos_flush();
}

static void run(const char *tag, char letter, WORD environment)
{
    DosRegs regs;

    make_tail(letter);
    block[0] = environment;
    block[1] = (WORD) tail;
    block[2] = dos_ds();
    block[3] = (WORD) fcb1;
    block[4] = dos_ds();
    block[5] = (WORD) fcb2;
    block[6] = dos_ds();
    dos_regs(&regs, 0x4B00);
    regs.dx = (WORD) child;
    regs.bx = (WORD) block;
    dos_int(0x21, &regs);
    dos_line(tag);
    dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
    dos_dec("ds_kept", regs.ds == dos_ds());
    dos_dec("es_kept", regs.es == dos_ds());
    dos_flush();
}

int dos_main(void)
{
    static const char mine[] = "D2X=1\0D2Y=two\0";
    static const char missing[] = "C:\\DOS\\NOSUCH.EXE";
    DosRegs regs;
    WORD inherited;
    WORD kept;
    WORD segment;
    WORD loaded;
    WORD i;

    psp = dos_entry[9];
    paths();
    {
        /* Copied before the first line: the kit's options share one buffer. */
        const char *option = dos_option('S');

        for (i = 0; option != 0 && option[i] != '\0' && i < sizeof(skipped) - 1; i++) {
            skipped[i] = option[i];
        }
        skipped[i] = '\0';
    }
    largest = free_now();
    dos_line("self");
    dos_text("skipped", skipped);
    dos_text("own", own);
    dos_hex("parent", dos_peekw(psp, 0x16), 4);
    dos_flush();

    /* One handle a child inherits, one opened with the no-inherit bit. */
    dos_regs(&regs, 0x3D00);
    regs.dx = (WORD) own;
    dos_int(0x21, &regs);
    inherited = (regs.flags & DOS_CARRY) != 0 ? 0xFFFFU : regs.ax;
    dos_regs(&regs, 0x3D80);
    regs.dx = (WORD) own;
    dos_int(0x21, &regs);
    kept = (regs.flags & DOS_CARRY) != 0 ? 0xFFFFU : regs.ax;
    dos_line("opened");
    dos_hex("inherited", inherited, 4);
    dos_hex("kept", kept, 4);
    dos_bytes("jft", psp, 0x18, 20);
    dos_flush();

    run("e1", 'A', 0);
    wait_code("e1_4d");
    show_free("free1");

    /* An environment of its own: two strings, and room after them. */
    dos_regs(&regs, 0x4800);
    regs.bx = 4;
    dos_int(0x21, &regs);
    segment = regs.ax;
    for (i = 0; i < 64; i++) {
        dos_poke(segment, i, i < sizeof(mine) ? (BYTE) mine[i] : 0);
    }
    run("e2", 'B', segment);
    wait_code("e2_4d");
    dos_regs(&regs, 0x4900);
    regs.es = segment;
    dos_int(0x21, &regs);
    show_free("free2");

    if (!skip('3')) {
        run("e3", 'C', 0);
        wait_code("e3_4d");
        show_free("free3");
    }

    /* 4B01h: loaded, not run. Its block gains SS:SP and CS:IP. */
    if (!skip('4')) {
        make_tail('A');
        block[0] = 0;
        block[1] = (WORD) tail;
        block[2] = dos_ds();
        block[3] = (WORD) fcb1;
        block[4] = dos_ds();
        block[5] = (WORD) fcb2;
        block[6] = dos_ds();
        block[7] = 0;
        block[8] = 0;
        block[9] = 0;
        block[10] = 0;
        dos_regs(&regs, 0x4B01);
        regs.dx = (WORD) child;
        regs.bx = (WORD) block;
        dos_int(0x21, &regs);
        dos_line("e4");
        dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
        dos_flush();
        if ((regs.flags & DOS_CARRY) == 0) {
            dos_regs(&regs, 0x6200);
            dos_int(0x21, &regs);
            loaded = regs.bx;
            dos_line("e4_block");
            dos_dec("ss_past_psp", block[8] > loaded);
            dos_dec("cs_past_psp", block[10] > loaded);
            dos_hex("at_stack", dos_peekw(block[8], block[7]), 4);
            dos_flush();
            dos_line("e4_psp");
            dos_dec("now_not_own", loaded != psp);
            dos_dec("parent_is_own", dos_peekw(loaded, 0x16) == psp);
            dos_dec("env_below", dos_peekw(loaded, 0x2C) < loaded);
            dos_dec("i22_in_own", dos_peekw(loaded, 0x0C) == psp + 0x10U);
            dos_bytes("jft", loaded, 0x18, 10);
            dos_flush();
            dos_regs(&regs, 0x5000);
            regs.bx = psp;
            dos_int(0x21, &regs);
            if (loaded != psp) {
                WORD environment = dos_peekw(loaded, 0x2C);

                dos_regs(&regs, 0x4900);
                regs.es = environment;
                dos_int(0x21, &regs);
                dos_line("e4_free");
                dos_dec("env_ax_is_header", regs.ax == environment - 1U);
                dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
                dos_regs(&regs, 0x4900);
                regs.es = loaded;
                dos_int(0x21, &regs);
                dos_dec("psp_ax_is_header", regs.ax == loaded - 1U);
                dos_dec("cf2", (regs.flags & DOS_CARRY) != 0);
                dos_flush();
            }
        }
        show_free("free4");
    }

    /* 4B03h: an overlay, at a block of ours. */
    if (!skip('5')) {
        dos_regs(&regs, 0x4800);
        regs.bx = 0x0800;
        dos_int(0x21, &regs);
        if ((regs.flags & DOS_CARRY) == 0) {
            segment = regs.ax;
            block[0] = segment;
            block[1] = segment;
            dos_regs(&regs, 0x4B03);
            regs.dx = (WORD) child;
            regs.bx = (WORD) block;
            dos_int(0x21, &regs);
            dos_line("e5");
            dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
            dos_hex("ax", regs.ax, 4);
            dos_flush();
            dos_regs(&regs, 0x4900);
            regs.es = segment;
            dos_int(0x21, &regs);
        }
        show_free("free5");
    }

    block[0] = 0;
    dos_regs(&regs, 0x4B00);
    regs.dx = (WORD) missing;
    regs.bx = (WORD) block;
    dos_int(0x21, &regs);
    {
        /* 59h asked before anything else is: a later call may change what it tells. */
        DosRegs extended;

        dos_regs(&extended, 0x5900);
        dos_int(0x21, &extended);
        dos_line("e6");
        dos_hex("ax", regs.ax, 4);
        dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
        dos_flush();
        dos_show("e6_59", &extended);
    }

    if (inherited != 0xFFFFU) {
        dos_regs(&regs, 0x3E00);
        regs.bx = inherited;
        dos_int(0x21, &regs);
    }
    if (kept != 0xFFFFU) {
        dos_regs(&regs, 0x3E00);
        regs.bx = kept;
        dos_int(0x21, &regs);
    }
    dos_end(0);

    return 0;
}
