/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * WIN87EM's __FPMATH, number by number: what it answers in AX and DX, and
 * what the coprocessor holds afterwards, its precision and rounding, its
 * status and its tags; and that a library which imports it too, loaded later,
 * changes nothing. The errors made here are ones the program masked.
 * Numbers go in as a double's words, for the compiler would call its own
 * library for a constant.
 */
#include "kit.h"

const char w16_name[] = "W16FPM";

typedef struct
{
    WORD ax, bx, cx, dx, si, di, es, ds, flags;
} FpRegs;

void fp_call(FpRegs *block);
void fp_state(WORD *out);
void fp_load(const double *value);
void fp_store(double *value);
void fp_divide(void);
void fp_wait(void);

#define BEGIN 0
#define RESET 1
#define END 2
#define SET_CONTROL 4
#define GET_CONTROL 5
#define ROUND 6
#define TAKE 7
#define STATUS 8
#define CLEAR 9
#define DEPTH 10
#define PRESENT 11
#define NOTE 12

#define PRECISION_AND_ROUNDING 0x0F00
/* All but C1, the last rounding's direction, which QEMU's processor does not tell. */
#define STATUS_SHOWN 0xFDFF
#define NEAREST 0x0000
#define DOWN 0x0400
#define UP 0x0800
#define CHOP 0x0C00
#define ERRORS_MASKED 0x133F

/* The words of a double, its sign first. */
typedef struct
{
    WORD high, next, third, low;
} Words;

static const Words one = {0x3FF0, 0, 0, 0};
static const Words three = {0x4008, 0, 0, 0};
static const Words nought = {0, 0, 0, 0};
static const Words two_and_a_half = {0x4004, 0, 0, 0};
static const Words minus_two_and_a_half = {0xC004, 0, 0, 0};
static const Words one_and_three_quarters = {0x3FFC, 0, 0, 0};
static const Words hundred_thousand_and_a_half = {0x40F8, 0x6A08, 0, 0};
static const Words minus_seventy_thousand_and_a_quarter = {0xC0F1, 0x1704, 0, 0};

static void push(const Words *number)
{
    WORD value[4];

    value[0] = number->low;
    value[1] = number->third;
    value[2] = number->next;
    value[3] = number->high;
    fp_load((const double *) value);
}

static void state(void)
{
    WORD now[3];

    fp_state(now);
    w16_hex("pr", now[0] & PRECISION_AND_ROUNDING, 4);
    w16_hex("sw", now[1] & STATUS_SHOWN, 4);
    w16_hex("tw", now[2], 4);
    w16_flush();
}

static void call(const char *tag, WORD number, WORD ax)
{
    FpRegs block;

    block.ax = ax;
    block.bx = number;
    block.cx = 0;
    block.dx = 0x5678;
    block.si = 0x2222;
    block.di = 0x3333;
    block.es = 0;
    fp_call(&block);
    w16_line(tag);
    w16_hex("in", ax, 4);
    if (number != ROUND) {
        w16_hex("ax", block.ax, 4);
    }
    if (number != BEGIN) {
        w16_hex("dx", block.dx, 4);
    }
    if (block.si != 0x2222 || block.di != 0x3333 || block.ds != w16_ds()) {
        w16_text("kept", "no");
    }
    state();
}

/* The top of the stack, taken off. */
static void top(const char *tag)
{
    WORD value[4];

    fp_store((double *) value);
    w16_line(tag);
    w16_hex("high", MAKELONG(value[2], value[3]), 8);
    w16_hex("low", MAKELONG(value[0], value[1]), 8);
    w16_flush();
}

static void whole(const Words *number, WORD rounding)
{
    push(number);
    call("round", ROUND, rounding);
    top("whole");
    push(number);
    call("take", TAKE, rounding);
}

static void roundings(const Words *number)
{
    whole(number, NEAREST);
    whole(number, DOWN);
    whole(number, UP);
    whole(number, CHOP);
}

/* A library that imports WIN87EM, loaded while the program has a number in the coprocessor. */
static void library(void)
{
    HINSTANCE loaded;

    call("set", SET_CONTROL, ERRORS_MASKED & ~PRECISION_AND_ROUNDING | DOWN);
    push(&one);
    loaded = LoadLibrary("W16FPL.DLL");
    w16_line("library");
    w16_dec("loaded", (WORD) loaded >= 32);
    state();
    call("get", GET_CONTROL, 0x1234);
    call("depth", DEPTH, 0x1234);
    FreeLibrary(loaded);
    top("still");
}

int w16_main(void)
{
    WORD number;

    w16_line("start");
    state();
    call("present", PRESENT, 0x1234);
    call("begin", BEGIN, 0x1234);
    call("get", GET_CONTROL, 0x1234);
    call("status", STATUS, 0x1234);
    call("depth", DEPTH, 0x1234);

    push(&one);
    push(&three);
    call("depth", DEPTH, 0x1234);
    fp_divide();
    call("inexact", STATUS, 0x1234);
    call("clear", CLEAR, 0x1234);
    call("status", STATUS, 0x1234);
    top("third");

    roundings(&two_and_a_half);
    roundings(&minus_two_and_a_half);
    roundings(&one_and_three_quarters);
    whole(&hundred_thousand_and_a_half, NEAREST);
    whole(&minus_seventy_thousand_and_a_quarter, NEAREST);

    /*
     * The control word: kept as given, the coprocessor's precision and rounding set from it. A word
     * of 0 masks nothing, so no error may be waiting then.
     */
    call("clear", CLEAR, 0x1234);
    call("set", SET_CONTROL, 0x0000);
    call("get", GET_CONTROL, 0x1234);
    call("set", SET_CONTROL, 0xFFFF);
    call("get", GET_CONTROL, 0x1234);
    push(&minus_two_and_a_half);
    call("take", TAKE, DOWN);
    call("set", SET_CONTROL, 0x1232);
    push(&one);
    push(&three);
    fp_divide();
    top("double");
    call("set", SET_CONTROL, ERRORS_MASKED);
    call("get", GET_CONTROL, 0x1234);

    /* A division by zero that the program masked: infinity, and the status says so. */
    call("clear", CLEAR, 0x1234);
    push(&one);
    push(&nought);
    fp_divide();
    call("zero", STATUS, 0x1234);
    top("endless");
    push(&one);
    call("reset", RESET, 0x1234);
    call("status", STATUS, 0x1234);
    call("get", GET_CONTROL, 0x1234);

    call("note", NOTE, 0x1234);
    for (number = NOTE + 1; number < NOTE + 4; number++) {
        call("none", number, 0x1234);
    }
    call("none", 0x8000, 0x1234);
    call("set", SET_CONTROL, ERRORS_MASKED);
    push(&one);
    call("end", END, 0x1234);
    fp_wait();
    call("get", GET_CONTROL, 0x1234);
    library();

    return 0;
}
