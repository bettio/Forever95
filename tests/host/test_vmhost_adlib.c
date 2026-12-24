/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The FM chip a DOS program finds (adlib.c): how AdLib's guide looks for it,
 * its timers against a time of the test's own, its ports and banks, a chip
 * that another program holds or that is lost, and what the end of a program
 * leaves sounding and in the registers.
 */
#include "host_test.h"

#include <string.h>

#include "adlib.h"

/* The PC timer's counts in 80 microseconds, rounded down as the timers round them. */
#define STEP_1 95U
#define STEP_2 381U
#define LOG_SIZE 1024U

/* The PC's chip: what was written to it, in order and as it stands. */
typedef struct
{
    uint32_t voices;
    uint32_t opened;
    uint32_t closed;
    bool held;
    uint8_t registers[ADLIB_REGISTERS];
    uint16_t log[LOG_SIZE];
    uint32_t count;
    uint32_t now;
    uint32_t asked_time;
} FakeChip;

static FakeChip chip;
static Adlib adlib;

static uint32_t chip_open(void *context)
{
    FakeChip *own = context;

    own->opened++;
    if (own->voices != 0) {
        own->held = true;
        memset(own->registers, 0, sizeof(own->registers));
    }

    return own->voices;
}

static bool chip_write(void *context, uint16_t number, uint8_t value)
{
    FakeChip *own = context;

    if (!own->held) {
        return false;
    }
    host_expect("a register of the chip's", number < ADLIB_REGISTERS);
    own->registers[number] = value;
    if (own->count < LOG_SIZE) {
        own->log[own->count++] = number;
    }

    return true;
}

static void chip_close(void *context)
{
    FakeChip *own = context;

    own->closed++;
    own->held = false;
}

static uint32_t chip_counts(void *context)
{
    FakeChip *own = context;

    own->asked_time++;

    return own->now;
}

static const AdlibHost chip_host = {chip_open, chip_write, chip_close, chip_counts};

static void start(uint32_t voices)
{
    memset(&chip, 0, sizeof(chip));
    memset(&adlib, 0xA5, sizeof(adlib));
    chip.voices = voices;
    adlib_start(&adlib, &chip_host, &chip);
}

static uint8_t in(uint16_t port)
{
    uint8_t value = 0;

    host_expect("a port of the chip's", adlib_port_in(&adlib, port, &value));

    return value;
}

static void out(uint16_t port, uint8_t value)
{
    host_expect("a port of the chip's", adlib_port_out(&adlib, port, value));
}

static void put(uint8_t number, uint8_t value)
{
    out(0x388, number);
    out(0x389, value);
}

static void test_found(void)
{
    start(ADLIB_VOICES_OPL2);
    put(0x04, 0x60);
    put(0x04, 0x80);
    host_expect_u32("both flags clear", in(0x388), 0x06);
    put(0x02, 0xFF);
    put(0x04, 0x21);
    chip.now += STEP_1 - 1U;
    host_expect_u32("not yet 80 microseconds", in(0x388), 0x06);
    chip.now++;
    host_expect_u32("timer 1 ran out", in(0x388), 0xC6);
    put(0x04, 0x60);
    put(0x04, 0x80);
    host_expect_u32("clear again", in(0x388), 0x06);
    host_expect_u32("the PC's chip asked for once", chip.opened, 1);
    host_expect_u32("and told nothing of the timers", chip.count, 0);

    start(ADLIB_VOICES_OPL3);
    host_expect_u32("a YMF262 leaves the two bits clear", in(0x388), 0x00);
}

static void test_ports(void)
{
    static const uint16_t others[] = {0x387, 0x38C, 0x21F, 0x224, 0x226, 0x227, 0x22A, 0x22E};
    uint8_t value;

    start(ADLIB_VOICES_OPL2);
    for (uint32_t i = 0; i < sizeof(others) / sizeof(others[0]); i++) {
        host_expect("not the chip's", !adlib_port_in(&adlib, others[i], &value));
        host_expect("nor to write", !adlib_port_out(&adlib, others[i], 0));
    }
    host_expect_u32("no other's access asks for the chip", chip.opened, 0);
    host_expect_u32("a card's status", in(0x220), 0x06);
    host_expect_u32("where a mono card has it", in(0x228), 0x06);
    host_expect_u32("the value's port reads as nothing", in(0x389), 0xFF);
    host_expect_u32("the second bank's too", in(0x38A), 0xFF);

    out(0x220, 0x40);
    out(0x221, 0x11);
    out(0x228, 0x41);
    out(0x229, 0x12);
    put(0x42, 0x13);
    host_expect_u32("by the card's port", chip.registers[0x40], 0x11);
    host_expect_u32("by the mono card's", chip.registers[0x41], 0x12);
    host_expect_u32("by the AdLib's", chip.registers[0x42], 0x13);
}

static void test_banks(void)
{
    start(ADLIB_VOICES_OPL2);
    put(0x40, 0x11);
    out(0x38A, 0x40);
    out(0x38B, 0x22);
    host_expect_u32("a YM3812 has no second bank", chip.registers[0x40], 0x11);
    host_expect_u32("nothing sent for one", chip.count, 1);
    out(0x389, 0x33);
    host_expect_u32("nor does it take the number", chip.registers[0x40], 0x33);

    start(ADLIB_VOICES_OPL3);
    out(0x38A, 0x05);
    out(0x38B, 0x01);
    out(0x222, 0x40);
    out(0x223, 0x22);
    host_expect_u32("a YMF262's mode", chip.registers[0x105], 0x01);
    host_expect_u32("a register of its second bank", chip.registers[0x140], 0x22);
    host_expect_u32("not the first bank's", chip.registers[0x40], 0x00);
    out(0x38A, 0x04);
    out(0x389, 0x3F);
    host_expect_u32("its four-operator voices, no timer", chip.registers[0x104], 0x3F);
}

static void test_timers(void)
{
    start(ADLIB_VOICES_OPL2);
    put(0x03, 0xFE);
    put(0x02, 0x00);
    put(0x04, 0x02);
    chip.now += 2U * STEP_2;
    host_expect_u32("two steps of 320 microseconds, not all gone", in(0x388), 0x06);
    chip.now++;
    host_expect_u32("timer 2 ran out", in(0x388), 0xA6);
    chip.asked_time = 0;
    host_expect_u32("and stays so", in(0x388), 0xA6);
    host_expect_u32("without asking the time", chip.asked_time, 0);

    /* It counts on through the clear: its next end is two steps after the last one. */
    chip.now += STEP_2;
    put(0x04, 0x80);
    host_expect_u32("cleared", in(0x388), 0x06);
    chip.now += STEP_2;
    host_expect_u32("not yet", in(0x388), 0x06);
    chip.now += 2U;
    host_expect_u32("its next end", in(0x388), 0xA6);

    put(0x04, 0x22);
    host_expect_u32("masked, its flag goes", in(0x388), 0x06);
    chip.now += 4U * STEP_2;
    host_expect_u32("and none comes", in(0x388), 0x06);

    put(0x04, 0x00);
    chip.now += 1000U * STEP_2;
    host_expect_u32("stopped", in(0x388), 0x06);

    start(ADLIB_VOICES_OPL2);
    chip.now = 0xFFFFFFF0U;
    put(0x02, 0xFF);
    put(0x03, 0xFF);
    put(0x04, 0x03);
    chip.now += STEP_1;
    host_expect_u32("across the count's end", in(0x388), 0xC6);
    put(0x04, 0x03);
    host_expect_u32("started again while it runs: nothing", in(0x388), 0xC6);
    chip.now += STEP_2;
    host_expect_u32("both", in(0x388), 0xE6);
    start(ADLIB_VOICES_OPL2);
    chip.asked_time = 0;
    (void) in(0x388);
    host_expect_u32("no timer runs, no time asked", chip.asked_time, 0);
}

static void test_not_there(void)
{
    start(0);
    host_expect_u32("no chip reads as nothing", in(0x388), 0xFF);
    put(0x04, 0x80);
    put(0x20, 0x01);
    host_expect_u32("whatever is written", in(0x388), 0xFF);
    host_expect_u32("nothing written anywhere", chip.count, 0);

    /* The program that held it has ended. */
    chip.voices = ADLIB_VOICES_OPL2;
    host_expect_u32("found as soon as it is free", in(0x388), 0x06);
}

static void test_ends(void)
{
    start(ADLIB_VOICES_OPL2);
    (void) in(0x388);
    adlib_release(&adlib);
    host_expect_u32("a look alone leaves nothing to write", chip.count, 0);
    host_expect_u32("and gives the chip back", chip.closed, 1);
    adlib_release(&adlib);
    host_expect_u32("once", chip.closed, 1);

    start(ADLIB_VOICES_OPL2);
    put(0x40, 0x11);
    put(0x80, 0x20);
    put(0x83, 0x35);
    put(0xA0, 0x44);
    put(0xB0, 0x32);
    put(0xB1, 0x12);
    put(0xBD, 0xF1);
    chip.count = 0;
    adlib_release(&adlib);
    host_expect_u32("the key up, the note's pitch kept", chip.registers[0xB0], 0x12);
    host_expect_u32("the drums' too", chip.registers[0xBD], 0xE0);
    host_expect_u32("a release without end is given one", chip.registers[0x80], 0x2F);
    host_expect_u32("one that ends is left", chip.registers[0x83], 0x35);
    for (uint32_t i = 0; i < chip.count; i++) {
        host_expect("a key that was up is not written", chip.log[i] != 0xB1);
    }

    chip.count = 0;
    host_expect_u32("the next program finds it", in(0x388), 0x06);
    host_expect_u32("asked for again", chip.opened, 2);
    host_expect_u32("the registers as they were", chip.registers[0x40], 0x11);
    host_expect_u32("the release as the program wrote it", chip.registers[0x80], 0x20);
    host_expect_u32("the pitch", chip.registers[0xA0], 0x44);
    host_expect_u32("the key up", chip.registers[0xB0], 0x12);
    for (uint32_t i = 0; i < chip.count; i++) {
        host_expect("no timer's register", chip.log[i] < 0x02 || chip.log[i] > 0x04);
        host_expect("no second bank's", chip.log[i] < 0x100);
    }

    start(ADLIB_VOICES_OPL3);
    out(0x38A, 0x05);
    out(0x38B, 0x01);
    out(0x38A, 0xB2);
    out(0x38B, 0x2A);
    adlib_release(&adlib);
    host_expect_u32("a key of the second bank's up", chip.registers[0x1B2], 0x0A);
    chip.count = 0;
    (void) in(0x388);
    host_expect_u32("a YMF262's mode first", chip.log[0], 0x105);
    host_expect_u32("on", chip.registers[0x105], 0x01);
    host_expect_u32("then the second bank's", chip.registers[0x1B2], 0x0A);
}

/* The chip's driver ended, and another started: the chip is asked for again. */
static void test_lost(void)
{
    start(ADLIB_VOICES_OPL2);
    put(0x40, 0x11);
    chip.held = false;
    put(0x41, 0x12);
    host_expect_u32("not asked for in the same breath", chip.opened, 1);
    host_expect_u32("found again", in(0x388), 0x06);
    host_expect_u32("asked for", chip.opened, 2);
    host_expect_u32("with what it had", chip.registers[0x40], 0x11);
    host_expect_u32("and what was lost", chip.registers[0x41], 0x12);
}

void test_vmhost_adlib(void)
{
    test_found();
    test_ports();
    test_banks();
    test_timers();
    test_not_there();
    test_ends();
    test_lost();
}
