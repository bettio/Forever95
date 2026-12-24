/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The FM chip of a DOS program's machine (ADR-369). Reading its status is all
 * a program can learn from it: the two timers' flags, and two bits that a
 * YM3812 sets and a YMF262 does not. A program finds the chip as AdLib's
 * guide told it to: both timers' flags clear, then timer 1 started and its
 * flag up 80 microseconds later. The registers of the timers are answered
 * here alone and never reach the PC's chip, whose own nobody listens to.
 */
#include "adlib.h"

#include <stddef.h>

/* An AdLib's ports, and a Sound Blaster's: both banks', and the first one's again. */
#define ADLIB_PORT 0x388U
#define CARD_PORT 0x220U
#define CARD_MONO_PORT 0x228U
#define CHIP_PORTS 4U
#define MONO_PORTS 2U
/* From the first port: an even one takes a register's number, the odd one its value. */
#define PORT_VALUE 1U
#define PORT_SECOND_BANK 2U
#define SECOND_BANK 0x100U

/* What a port nobody answers reads as. */
#define NOTHING 0xFFU

#define REGISTER_TIMER 0x02U
#define REGISTER_TIMER_CONTROL 0x04U
#define REGISTER_RELEASES 0x80U
#define REGISTER_KEYS 0xB0U
#define REGISTER_RHYTHM 0xBDU
#define REGISTER_OPL3_MODE 0x105U
#define LAST_OF_BANK 0xF5U
#define OPERATOR_REGISTERS 0x16U
#define BANK_VOICES 9U
#define KEY_ON 0x20U
#define DRUM_KEYS 0x1FU
#define RELEASE_RATE 0x0FU

/* The control register: the flags cleared and the rest unread, or a mask and a start for each. */
#define CONTROL_CLEAR 0x80U
#define CONTROL_MASK_1 0x40U
#define CONTROL_START_1 0x01U

#define STATUS_ANY 0x80U
#define STATUS_TIMER_1 0x40U
#define STATUS_OPL2 0x06U

/*
 * A timer's step is 80 microseconds, the second's four times as long: 1050 and
 * 4200 elevenths of the PC timer's counts.
 */
#define TIMER_RANGE 256U
#define TIMER_STEP 1050U
#define TIMER_STEP_DIVISOR 11U

static bool chip_port(uint16_t port, uint32_t *at_out)
{
    if (port >= ADLIB_PORT && port < ADLIB_PORT + CHIP_PORTS) {
        *at_out = port - ADLIB_PORT;
    } else if (port >= CARD_PORT && port < CARD_PORT + CHIP_PORTS) {
        *at_out = port - CARD_PORT;
    } else if (port >= CARD_MONO_PORT && port < CARD_MONO_PORT + MONO_PORTS) {
        *at_out = port - CARD_MONO_PORT;
    } else {
        return false;
    }

    return true;
}

/* A register of the PC's chip; one that is gone, its driver with it, is asked for again. */
static void write_chip(Adlib *adlib, uint32_t number, uint8_t value)
{
    if (adlib->voices != 0 && !adlib->host->write(adlib->context, (uint16_t) number, value)) {
        adlib->voices = 0;
    }
}

static uint32_t registers_of(const Adlib *adlib)
{
    return adlib->voices < ADLIB_VOICES_OPL3 ? SECOND_BANK : ADLIB_REGISTERS;
}

static bool timer_register(uint32_t number)
{
    return number >= REGISTER_TIMER && number <= REGISTER_TIMER_CONTROL;
}

/*
 * The registers as this machine's programs left them, on a chip that others
 * may have had since: a PC's keeps them from program to program, and a
 * resident one counts on it. The second bank hears nothing before the chip
 * is told to be a YMF262.
 */
static void restore(Adlib *adlib)
{
    uint32_t count = registers_of(adlib);

    if (count > SECOND_BANK) {
        write_chip(adlib, REGISTER_OPL3_MODE, adlib->registers[REGISTER_OPL3_MODE]);
    }
    for (uint32_t bank = 0; bank < count; bank += SECOND_BANK) {
        for (uint32_t i = 1; i <= LAST_OF_BANK; i++) {
            uint32_t number = bank + i;

            if (!timer_register(number) && number != REGISTER_OPL3_MODE) {
                write_chip(adlib, number, adlib->registers[number]);
            }
        }
    }
}

/* Whether the PC's chip is this program's, asked for if it is not yet. */
static bool take(Adlib *adlib)
{
    if (adlib->voices != 0) {
        return true;
    }
    adlib->voices = adlib->host->open(adlib->context);
    if (adlib->voices != 0 && adlib->written) {
        restore(adlib);
    }

    return adlib->voices != 0;
}

static void count_timer(Adlib *adlib, uint32_t which, uint32_t now)
{
    AdlibTimer *timer = &adlib->timers[which];
    uint32_t step = which == 0 ? TIMER_STEP : 4U * TIMER_STEP;
    uint32_t period = (TIMER_RANGE - timer->preset) * step / TIMER_STEP_DIVISOR;
    uint32_t gone = now - timer->since;

    if (!timer->running || gone < period) {
        return;
    }
    timer->since += gone - gone % period;
    timer->over = timer->over || !timer->masked;
}

static void control_timers(Adlib *adlib, uint8_t value)
{
    uint32_t now = adlib->host->counts(adlib->context);

    for (uint32_t i = 0; i < ADLIB_TIMERS; i++) {
        AdlibTimer *timer = &adlib->timers[i];
        bool starts = (value & (CONTROL_START_1 << i)) != 0;

        count_timer(adlib, i, now);
        if ((value & CONTROL_CLEAR) != 0) {
            timer->over = false;
            continue;
        }
        timer->masked = (value & (CONTROL_MASK_1 >> i)) != 0;
        if (timer->masked || (starts && !timer->running)) {
            timer->over = false;
        }
        if (starts && !timer->running) {
            timer->since = now;
        }
        timer->running = starts;
    }
}

static uint8_t status(Adlib *adlib)
{
    uint8_t value = adlib->voices < ADLIB_VOICES_OPL3 ? STATUS_OPL2 : 0;

    for (uint32_t i = 0; i < ADLIB_TIMERS; i++) {
        const AdlibTimer *timer = &adlib->timers[i];

        /* The time costs a call, and most reads are a program's wait between two writes. */
        if (timer->running && !timer->over) {
            count_timer(adlib, i, adlib->host->counts(adlib->context));
        }
        if (timer->over) {
            value |= (uint8_t) (STATUS_ANY | (STATUS_TIMER_1 >> i));
        }
    }

    return value;
}

static void write_register(Adlib *adlib, uint8_t value)
{
    uint32_t number = adlib->index;

    if (number == REGISTER_TIMER_CONTROL) {
        control_timers(adlib, value);
    } else if (timer_register(number)) {
        adlib->timers[number - REGISTER_TIMER].preset = value;
    } else {
        adlib->registers[number] = value;
        adlib->written = true;
        write_chip(adlib, number, value);
    }
}

void adlib_start(Adlib *adlib, const AdlibHost *host, void *context)
{
    adlib->host = host;
    adlib->context = context;
    adlib->voices = 0;
    adlib->index = 0;
    adlib->written = false;
    for (uint32_t i = 0; i < ADLIB_TIMERS; i++) {
        AdlibTimer *timer = &adlib->timers[i];

        timer->preset = 0;
        timer->running = false;
        timer->masked = false;
        timer->over = false;
        timer->since = 0;
    }
    for (uint32_t i = 0; i < ADLIB_REGISTERS; i++) {
        adlib->registers[i] = 0;
    }
}

bool adlib_port_in(Adlib *adlib, uint16_t port, uint8_t *value_out)
{
    uint32_t at;

    if (!chip_port(port, &at)) {
        return false;
    }
    *value_out = at == 0 && take(adlib) ? status(adlib) : NOTHING;

    return true;
}

bool adlib_port_out(Adlib *adlib, uint16_t port, uint8_t value)
{
    uint32_t at;

    if (!chip_port(port, &at)) {
        return false;
    }
    /* A YM3812 has no second bank: QEMU's would hear its first bank there. */
    if (!take(adlib) || (at >= PORT_SECOND_BANK && adlib->voices < ADLIB_VOICES_OPL3)) {
        return true;
    }
    if ((at & PORT_VALUE) != 0) {
        write_register(adlib, value);
    } else {
        adlib->index = (uint16_t) ((at >= PORT_SECOND_BANK ? SECOND_BANK : 0U) | value);
    }

    return true;
}

/*
 * Every key up, as its program would have left it. A voice whose release
 * never ends gets the fastest one there is, but not for good: the registers
 * keep what the program wrote.
 */
static void let_go(Adlib *adlib, uint32_t bank)
{
    for (uint32_t i = 0; i < OPERATOR_REGISTERS; i++) {
        uint32_t number = bank + REGISTER_RELEASES + i;
        uint8_t value = adlib->registers[number];

        if ((value & RELEASE_RATE) == 0) {
            write_chip(adlib, number, value | RELEASE_RATE);
        }
    }
    for (uint32_t voice = 0; voice < BANK_VOICES; voice++) {
        uint32_t number = bank + REGISTER_KEYS + voice;

        if ((adlib->registers[number] & KEY_ON) != 0) {
            adlib->registers[number] &= (uint8_t) ~KEY_ON;
            write_chip(adlib, number, adlib->registers[number]);
        }
    }
}

void adlib_release(Adlib *adlib)
{
    if (adlib->voices == 0) {
        return;
    }
    if (adlib->written) {
        for (uint32_t bank = 0; bank < registers_of(adlib); bank += SECOND_BANK) {
            let_go(adlib, bank);
        }
        if ((adlib->registers[REGISTER_RHYTHM] & DRUM_KEYS) != 0) {
            adlib->registers[REGISTER_RHYTHM] &= (uint8_t) ~DRUM_KEYS;
            write_chip(adlib, REGISTER_RHYTHM, adlib->registers[REGISTER_RHYTHM]);
        }
    }
    adlib->host->close(adlib->context);
    adlib->voices = 0;
}
