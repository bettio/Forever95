/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The driver of a Sound Blaster's or an AdLib's FM chip (ADR-729): a YM3812
 * (OPL2) or a YMF262 (OPL3) at port 388h. It finds the chip, offers it to the
 * kernel, and gives it the register writes the kernel passes on; it knows
 * nothing of notes.
 */

#include <stdbool.h>
#include <stdint.h>

#include "forever95/fm_server.h"
#include "forever95/leave.h"
#include "microkit.h"

/* From the chip's base: each bank an index and a data port; the first reads as the status. */
#define PORT_INDEX 0U
#define PORT_DATA 1U
#define PORT_BANK 2U
#define PORT_STATUS 0U
#define BANK_REGISTERS 0x100U

#define REGISTER_WAVE_SELECT 0x01U
#define WAVE_SELECT_ON 0x20U
#define REGISTER_TIMER_1 0x02U
#define REGISTER_TIMER_CONTROL 0x04U
#define TIMERS_MASKED 0x60U
#define TIMERS_RESET 0x80U
#define TIMER_1_START 0x21U
#define REGISTER_KEYBOARD_SPLIT 0x08U
#define REGISTER_OPERATORS 0x20U
#define REGISTER_LEVELS 0x40U
#define REGISTER_ATTACKS 0x60U
#define REGISTER_RELEASES 0x80U
#define REGISTER_KEYS 0xB0U
#define REGISTER_RHYTHM 0xBDU
#define REGISTER_CONNECTIONS 0xC0U
#define REGISTER_WAVES 0xE0U
#define REGISTER_FOUR_OPERATORS 0x104U
#define REGISTER_OPL3_MODE 0x105U
#define OPERATOR_REGISTERS 0x16U
#define BANK_VOICES 9U
#define LEVEL_SILENT 0x3FU
#define RATES_FASTEST 0xFFU

#define STATUS_TIMERS 0xE0U
#define STATUS_TIMER_1_OUT 0xC0U
/* Read as ones from a YM3812, as zeros from a YMF262. */
#define STATUS_OPL2 0x06U

/* Timer 1 runs out 80 microseconds after its start; a port read takes about half a one at least. */
#define TIMER_READS 200U

/*
 * How long a chip is busy after its index and after its data, in port reads:
 * the YM3812's 3.3 and 23 microseconds, as AdLib's own guide counts them, and
 * the YMF262's 2.2 after either.
 */
#define OPL2_INDEX_READS 6U
#define OPL2_DATA_READS 35U
#define OPL3_READS 2U

#define KERNEL_CHANNEL 0U

/* Written by the start list from its setvars. */
uintptr_t chip_id;
uintptr_t chip_base;
uintptr_t server_at;

static uint32_t index_reads = OPL2_INDEX_READS;
static uint32_t data_reads = OPL2_DATA_READS;
static uint32_t voices;
static uint32_t silenced;

static uint8_t status(void)
{
    return (uint8_t) microkit_x86_ioport_read_8((microkit_ioport) chip_id, chip_base + PORT_STATUS);
}

static void wait_reads(uint32_t count)
{
    for (uint32_t i = 0; i < count; i++) {
        (void) status();
    }
}

static void chip_write(uint32_t number, uint8_t value)
{
    uintptr_t port = chip_base + (number >= BANK_REGISTERS ? PORT_BANK : 0U);

    microkit_x86_ioport_write_8((microkit_ioport) chip_id, port + PORT_INDEX, (uint8_t) number);
    wait_reads(index_reads);
    microkit_x86_ioport_write_8((microkit_ioport) chip_id, port + PORT_DATA, value);
    wait_reads(data_reads);
}

/* Whether timer 1 runs when it is started through the bank from @p bank on. */
static bool timer_runs(uint32_t bank)
{
    chip_write(bank + REGISTER_TIMER_CONTROL, TIMERS_MASKED);
    chip_write(bank + REGISTER_TIMER_CONTROL, TIMERS_RESET);
    if ((status() & STATUS_TIMERS) != 0) {
        return false;
    }
    chip_write(bank + REGISTER_TIMER_1, 0xFFU);
    chip_write(bank + REGISTER_TIMER_CONTROL, TIMER_1_START);
    wait_reads(TIMER_READS);

    bool ran = (status() & STATUS_TIMERS) == STATUS_TIMER_1_OUT;

    chip_write(bank + REGISTER_TIMER_CONTROL, TIMERS_MASKED);
    chip_write(bank + REGISTER_TIMER_CONTROL, TIMERS_RESET);

    return ran;
}

/*
 * The chip, by its status and by what its second bank does. The timers are
 * the first bank's alone on a YMF262; an emulated YM3812 may answer with a
 * YMF262's status and hear its own registers at the second bank's ports too,
 * as QEMU's does. Such a one is never busy.
 */
static bool find_chip(void)
{
    if (!timer_runs(0)) {
        return false;
    }
    if ((status() & STATUS_OPL2) != 0) {
        voices = FM_VOICES_OPL2;
    } else if (timer_runs(BANK_REGISTERS)) {
        voices = FM_VOICES_OPL2;
        index_reads = 0;
        data_reads = 0;
    } else {
        voices = FM_VOICES_OPL3;
        index_reads = OPL3_READS;
        data_reads = OPL3_READS;
    }

    return true;
}

static void silence_bank(uint32_t bank)
{
    for (uint32_t voice = 0; voice < BANK_VOICES; voice++) {
        chip_write(bank + REGISTER_KEYS + voice, 0);
    }
    for (uint32_t i = 0; i < OPERATOR_REGISTERS; i++) {
        chip_write(bank + REGISTER_LEVELS + i, LEVEL_SILENT);
        chip_write(bank + REGISTER_ATTACKS + i, RATES_FASTEST);
        chip_write(bank + REGISTER_RELEASES + i, RATES_FASTEST);
        chip_write(bank + REGISTER_OPERATORS + i, 0);
        chip_write(bank + REGISTER_WAVES + i, 0);
    }
    for (uint32_t voice = 0; voice < BANK_VOICES; voice++) {
        chip_write(bank + REGISTER_CONNECTIONS + voice, 0);
    }
}

/* Every note off at once, and the chip as a program finds it: a YM3812, whatever it is. */
static void silence(void)
{
    chip_write(REGISTER_WAVE_SELECT, WAVE_SELECT_ON);
    silence_bank(0);
    chip_write(REGISTER_RHYTHM, 0);
    chip_write(REGISTER_KEYBOARD_SPLIT, 0);
    if (voices == FM_VOICES_OPL3) {
        chip_write(REGISTER_OPL3_MODE, 1);
        chip_write(REGISTER_FOUR_OPERATORS, 0);
        silence_bank(BANK_REGISTERS);
        chip_write(REGISTER_OPL3_MODE, 0);
    }
}

void init(void)
{
    FmServer *server = (FmServer *) server_at;

    if (!find_chip()) {
        microkit_dbg_puts("no FM chip at 388h\n");
        forever95_leave();
    }
    silence();
    microkit_dbg_puts(voices == FM_VOICES_OPL3 ? "an OPL3 at 388h, 18 voices\n"
                                               : "an OPL2 at 388h, 9 voices\n");
    server->magic = FM_SERVER_MAGIC;
    server->version = FM_SERVER_VERSION;
    server->voices = voices;
    if (forever95_offer_fm(server, KERNEL_CHANNEL) != 1) {
        microkit_dbg_puts("the kernel has an FM chip already\n");
        forever95_leave();
    }
}

void notified(microkit_channel ch)
{
    FmServer *server = (FmServer *) server_at;

    (void) ch;
    for (;;) {
        /* Looked at before every write: a holder that ended is not played to its end. */
        if (server->silenced != silenced) {
            silenced = server->silenced;
            server->taken = server->silent_from;
            silence();
        }
        if (server->taken == server->added) {
            return;
        }

        uint32_t write = server->writes[server->taken % FM_SERVER_RING];

        chip_write((write >> 8) & (2U * BANK_REGISTERS - 1U), (uint8_t) write);
        server->taken++;
    }
}
