/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The coprocessor's errors as WIN87EM tells a program of them, at the waits
 * that Windows' loader makes INT 3Dh: what the loader makes of each kind of
 * floating-point place; which errors come to the program's handler, by the
 * control word it set, and what the library's status keeps; which of its
 * calls an error outlives; how the handler finds the registers and the
 * stack; and that it may leave for good.
 */
#include "kit.h"

const char w16_name[] = "W16FPERR";

typedef struct
{
    WORD ax, bx, cx, dx, si, di, es, ds, flags;
} FpRegs;

void fp_call(FpRegs *block);
void fp_state(WORD *out);
void fp_wait(void);

void err_make(int kind);
int err_try(int kind);
void err_watched(WORD *after);
void err_compiled(double *out);
void FAR PASCAL ERR_HANDLER(void);
#pragma aux ERR_HANDLER "ERR_HANDLER"
extern int err_calls;
#pragma aux err_calls "err_calls_"
extern WORD err_code;
#pragma aux err_code "err_code_"
extern int err_leave;
#pragma aux err_leave "err_leave_"
extern WORD err_seen[24];
#pragma aux err_seen "err_seen_"
void places(void);
#pragma aux places "places_"

#define BEGIN 0
#define RESET 1
#define END 2
#define HANDLER 3
#define SET_CONTROL 4
#define STATUS 8
#define CLEAR 9

#define AS_IT_STARTS 0x1332
#define ZERO_DIVIDE 0
#define OVERFLOW 3
#define FULL_STACK 7
#define KINDS 11
/* The status but its condition bits, which QEMU's processor does not all set as a PC's does. */
#define STATUS_SHOWN 0xF8FF

static const char *const kinds[KINDS] = {"zero",    "invalid", "root",  "over", "under", "denormal",
                                         "inexact", "stack",   "empty", "both", "none"};

static WORD call(WORD number, WORD ax, WORD dx)
{
    FpRegs block;

    block.ax = ax;
    block.bx = number;
    block.cx = 0;
    block.dx = dx;
    block.si = 0;
    block.di = 0;
    block.es = 0;
    fp_call(&block);

    return block.ax;
}

/*
 * The coprocessor as new, with the control word @p word. Its state is read,
 * which loads it again, for QEMU's processor raises no error after one that was
 * answered until that is done.
 */
static void ready(WORD word)
{
    WORD now[3];

    call(RESET, 0, 0);
    fp_state(now);
    call(SET_CONTROL, word, 0);
    err_calls = 0;
    err_code = 0;
}

static void loader(void)
{
    const BYTE FAR *at = (const BYTE FAR *) places;
    int place, byte;

    for (place = 0; place < 6; place++) {
        w16_line("place");
        for (byte = 0; byte < 4; byte++) {
            w16_hex("b", at[4 * place + byte], 2);
        }
        w16_flush();
    }
}

static void every_error(WORD word)
{
    char tag[8];
    WORD now[3];
    int kind;

    wsprintf(tag, "%04X", word);
    for (kind = 0; kind < KINDS; kind++) {
        ready(word);
        err_make(kind);
        fp_wait();
        fp_state(now);
        w16_line(tag);
        w16_text("kind", kinds[kind]);
        w16_dec("calls", err_calls);
        w16_hex("ax", err_code, 4);
        w16_hex("sw", now[1] & STATUS_SHOWN, 4);
        if (kind != FULL_STACK) {
            w16_hex("tw", now[2], 4);
        }
        w16_hex("status", call(STATUS, 0, 0), 4);
        fp_wait();
        w16_dec("again", err_calls);
        w16_flush();
    }
}

/* An error, a call of the library before any wait, then the wait; and an error told as ever. */
static void before_the_wait(const char *tag, WORD number)
{
    WORD answer;

    ready(AS_IT_STARTS);
    err_make(ZERO_DIVIDE);
    answer = call(number, 0, 0);
    fp_wait();
    w16_line(tag);
    w16_hex("ax", answer, 4);
    w16_dec("calls", err_calls);
    w16_hex("status", call(STATUS, 0, 0), 4);
    ready(AS_IT_STARTS);
    err_make(ZERO_DIVIDE);
    fp_wait();
    w16_dec("next", err_calls);
    w16_flush();
}

static void as_the_handler_sees_it(void)
{
    WORD after[10];
    const WORD *stack = &err_seen[10];
    WORD frame;

    ready(AS_IT_STARTS);
    err_watched(after);
    w16_line("handler");
    w16_hex("ax", err_seen[0], 4);
    w16_hex("bx", err_seen[1], 4);
    w16_hex("cx", err_seen[2], 4);
    w16_hex("dx", err_seen[3], 4);
    w16_hex("si", err_seen[4], 4);
    w16_hex("di", err_seen[5], 4);
    w16_dec("es", err_seen[6] == w16_ds());
    w16_dec("ss", err_seen[7] == w16_ds());
    w16_flush();
    /* Its frame, the library's entry's behind it, and in that what the wait was called with. */
    frame = (err_seen[8] - err_seen[9]) / 2;
    w16_line("stack");
    w16_hex("deep", after[9] - err_seen[9], 4);
    w16_hex("bp", err_seen[8] - err_seen[9], 4);
    w16_hex("link", stack[frame] - 1 - err_seen[8], 4);
    frame = (stack[frame] - 1 - err_seen[9]) / 2;
    w16_hex("ax", stack[frame - 2], 4);
    w16_dec("bp0", stack[frame] - 1 == after[8]);
    w16_dec("ip", stack[frame + 1] == after[7]);
    w16_dec("cs", stack[frame + 2] == HIWORD((DWORD) (void FAR *) ERR_HANDLER));
    w16_flush();
    w16_line("after");
    w16_hex("ax", after[0], 4);
    w16_hex("bx", after[1], 4);
    w16_hex("cx", after[2], 4);
    w16_hex("dx", after[3], 4);
    w16_hex("si", after[4], 4);
    w16_hex("di", after[5], 4);
    w16_dec("sp", after[6]);
    w16_flush();
}

/* More times than calls into the program could nest. */
static void leaves(void)
{
    int turn, left = 0;

    err_leave = 1;
    for (turn = 0; turn < 40; turn++) {
        ready(AS_IT_STARTS);
        left += err_try(turn % 2 == 0 ? ZERO_DIVIDE : OVERFLOW);
        left += 100 * err_calls;
    }
    err_leave = 0;
    w16_line("leaves");
    w16_dec("left", left);
    w16_hex("ax", err_code, 4);
    w16_flush();
}

static void compiled(void)
{
    static double out;

    ready(AS_IT_STARTS);
    err_compiled(&out);
    w16_line("compiled");
    w16_dec("calls", err_calls);
    w16_hex("ax", err_code, 4);
    w16_flush();
}

int w16_main(void)
{
    loader();
    call(BEGIN, 0, 0);
    call(HANDLER, LOWORD((DWORD) (void FAR *) ERR_HANDLER),
         HIWORD((DWORD) (void FAR *) ERR_HANDLER));
    every_error(AS_IT_STARTS);
    every_error(0x133F);
    every_error(0x1300);
    every_error(0x1336);
    as_the_handler_sees_it();
    leaves();
    compiled();
    before_the_wait("reset", RESET);
    before_the_wait("clear", CLEAR);
    before_the_wait("status", STATUS);
    before_the_wait("begin", BEGIN);
    call(END, 0, 0);
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
