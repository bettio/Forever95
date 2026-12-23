/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * BREAKS: ^C at a call that reads a key, and what DOS does after INT 23h's
 * handler returns: an IRET, or a far return with the carry clear, makes the
 * call again, which reads the next key; a far return with the carry set ends
 * the program, and its parent reads type 1 from 4Dh; DOS's own handler ends it
 * so too. The keys are put in the BIOS's buffer here, ^C first. 0Bh, which
 * reads no key, takes a ^C it meets all the same, and tells of the key after
 * it. The handler has the carry clear, whatever the call had, and the call's
 * caller has its own back. A handler that asks for a key itself, as
 * COMMAND.COM's asks whether to end a batch job, meets a second ^C there and
 * returns from its own call, the carry set, to ask again (PROVISIONAL). A
 * program that chains INT 21h changes none of it: its call is made again once,
 * and comes back with its caller's flags but for what DOS answers there. The
 * children are this program again, the tail a letter: C ends through its own
 * handler, D through DOS's, E by the answer to such a question.
 */
#include "kit.h"

const char dos_name[] = "BREAKS";

#define BUFFER_START 0x1EU
#define BUFFER_END 0x3EU
#define KEY_CTRL_C 0x2E03U
#define KEY_X 0x2D78U
#define KEY_N 0x316EU
#define KEY_Y 0x1579U
#define ZERO 0x40U
/* dos_int halves flags_in for its carry, so this one goes in with ZF clear, and 0 with it set. */
#define FLAGS_NOT_ZERO 2U

static char own[80];
static char tail[8];
static BYTE fcb[16] = {0, ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' '};
static WORD block[7];

/* A key at the BIOS buffer's tail, as INT 9 would have put it. */
static void put_key(WORD key)
{
    WORD at = dos_peekw(0x40, 0x1C);
    WORD next = (WORD) (at + 2U == BUFFER_END ? BUFFER_START : at + 2U);

    dos_pokew(0x40, at, key);
    dos_pokew(0x40, 0x1C, next);
}

static WORD read_key(void)
{
    DosRegs regs;

    dos_regs(&regs, 0x0100);
    dos_int(0x21, &regs);

    return (WORD) (regs.ax & 0xFFU);
}

/* ^C, then x: the call broken, then made again. */
static void broken_read(const char *tag)
{
    WORD breaks = dos_breaks;
    WORD key;

    put_key(KEY_CTRL_C);
    put_key(KEY_X);
    key = read_key();
    dos_line(tag);
    dos_hex("al", key, 2);
    dos_dec("handler_calls", (long) (dos_breaks - breaks));
    dos_flush();
}

/* The same with the carry set at the call, the handler's far return leaving the one it was given. */
static void broken_with_carry(const char *tag)
{
    WORD breaks = dos_breaks;
    DosRegs regs;

    put_key(KEY_CTRL_C);
    put_key(KEY_X);
    dos_regs(&regs, 0x0100);
    regs.flags_in = DOS_CARRY;
    dos_int(0x21, &regs);
    dos_line(tag);
    dos_hex("al", regs.ax & 0xFFU, 2);
    dos_dec("handler_calls", (long) (dos_breaks - breaks));
    dos_dec("cf", (long) (regs.flags & DOS_CARRY));
    dos_flush();
}

/* ^C, a second at the handler's question, no for an answer, then x for the call made again. */
static void broken_question(const char *tag)
{
    WORD breaks = dos_breaks;
    WORD again = dos_asked_again;
    WORD key;

    put_key(KEY_CTRL_C);
    put_key(KEY_CTRL_C);
    put_key(KEY_N);
    put_key(KEY_X);
    key = read_key();
    dos_line(tag);
    dos_hex("al", key, 2);
    dos_dec("handler_calls", (long) (dos_breaks - breaks));
    dos_dec("asked_again", (long) (dos_asked_again - again));
    dos_flush();
}

/* ^C, then x: 0Bh broken, then made again, with the x still to be read. */
static void broken_look(const char *tag)
{
    WORD breaks = dos_breaks;
    DosRegs regs;

    put_key(KEY_CTRL_C);
    put_key(KEY_X);
    dos_regs(&regs, 0x0B00);
    dos_int(0x21, &regs);
    dos_line(tag);
    dos_hex("al", regs.ax & 0xFFU, 2);
    dos_dec("handler_calls", (long) (dos_breaks - breaks));
    dos_regs(&regs, 0x0700);
    dos_int(0x21, &regs);
    dos_hex("key", regs.ax & 0xFFU, 2);
    dos_flush();
}

/* ^C, x and n at an 08h through dos_h21: x answers, and n is still there for the next call. */
static void broken_chained(const char *tag)
{
    WORD breaks = dos_breaks;
    DosRegs regs;

    put_key(KEY_CTRL_C);
    put_key(KEY_X);
    put_key(KEY_N);
    dos_regs(&regs, 0x0800);
    dos_int(0x21, &regs);
    dos_line(tag);
    dos_hex("al", regs.ax & 0xFFU, 2);
    dos_dec("handler_calls", (long) (dos_breaks - breaks));
    dos_dec("cf", (long) (regs.flags & DOS_CARRY));
    dos_flush();
}

/* 06h's ZF through dos_h21, each time the other way than it went in: a key, then none. */
static void look_chained(const char *tag)
{
    DosRegs regs;

    dos_line(tag);
    dos_regs(&regs, 0x0600);
    regs.dx = 0xFFU;
    dos_int(0x21, &regs);
    dos_hex("key", regs.ax & 0xFFU, 2);
    dos_dec("zf", (long) ((regs.flags & ZERO) != 0));
    dos_regs(&regs, 0x0600);
    regs.dx = 0xFFU;
    regs.flags_in = FLAGS_NOT_ZERO;
    dos_int(0x21, &regs);
    dos_hex("none", regs.ax & 0xFFU, 2);
    dos_dec("zf", (long) ((regs.flags & ZERO) != 0));
    dos_flush();
}

static void set_break_vector(WORD segment, WORD offset)
{
    DosRegs regs;

    dos_regs(&regs, 0x2523);
    regs.ds = segment;
    regs.dx = offset;
    dos_int(0x21, &regs);
}

/* Its own path, from its environment's end. */
static void own_path(WORD psp)
{
    WORD env = dos_peekw(psp, 0x2C);
    WORD at = 0;
    WORD n = 0;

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
}

/* This program again, its tail a letter: what 4Dh says of its end. */
static WORD run_child(char letter)
{
    DosRegs regs;

    tail[0] = 2;
    tail[1] = ' ';
    tail[2] = letter;
    tail[3] = '\r';
    block[0] = 0;
    block[1] = (WORD) tail;
    block[2] = dos_ds();
    block[3] = (WORD) fcb;
    block[4] = dos_ds();
    block[5] = (WORD) fcb;
    block[6] = dos_ds();
    dos_regs(&regs, 0x4B00);
    regs.dx = (WORD) own;
    regs.bx = (WORD) block;
    dos_int(0x21, &regs);
    if ((regs.flags & DOS_CARRY) != 0) {
        return 0xFFFFU;
    }
    dos_regs(&regs, 0x4D00);
    dos_int(0x21, &regs);

    return regs.ax;
}

int dos_main(void)
{
    char mode = dos_argument()[0];
    DosRegs regs;
    WORD psp;

    dos_regs(&regs, 0x6200);
    dos_int(0x21, &regs);
    psp = regs.bx;
    /* Set with 25h: the kit's hook keeps the handler it put there at the start. */
    if (mode == 'C') {
        set_break_vector(dos_cs(), DOS_HANDLER(dos_h23_carry));
        put_key(KEY_CTRL_C);
        (void) read_key();
        return 9;
    }
    if (mode == 'D') {
        /* The vector it started with, its parent's: DOS's own. */
        set_break_vector(dos_peekw(psp, 0x10), dos_peekw(psp, 0x0E));
        put_key(KEY_CTRL_C);
        (void) read_key();
        return 9;
    }
    if (mode == 'E') {
        set_break_vector(dos_cs(), DOS_HANDLER(dos_h23_asks));
        put_key(KEY_CTRL_C);
        put_key(KEY_CTRL_C);
        put_key(KEY_Y);
        (void) read_key();
        return 9;
    }
    own_path(psp);

    /* The kit's own handler, which every program here starts with, returns with IRET. */
    broken_read("iret");
    broken_look("look");
    set_break_vector(dos_cs(), DOS_HANDLER(dos_h23_clear));
    broken_read("far_clear");
    set_break_vector(dos_cs(), DOS_HANDLER(dos_h23_found));
    broken_with_carry("carry_in");
    set_break_vector(dos_cs(), DOS_HANDLER(dos_h23_asks));
    broken_question("asks_no");
    dos_line("asks_yes");
    dos_hex("code", run_child('E'), 4);
    dos_flush();
    dos_line("far_carry");
    dos_hex("code", run_child('C'), 4);
    dos_flush();
    set_break_vector(dos_peekw(psp, 0x10), dos_peekw(psp, 0x0E));
    dos_line("dos_own");
    dos_hex("code", run_child('D'), 4);
    dos_flush();
    (void) dos_hook(0x21, DOS_HANDLER(dos_h21));
    set_break_vector(dos_cs(), DOS_HANDLER(dos_h23_asks));
    broken_question("chained_asks");
    set_break_vector(dos_cs(), DOS_HANDLER(dos_h23_found));
    broken_chained("chained");
    look_chained("chained_06");
    dos_end(0);

    return 0;
}
