/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A PC's clocks in a kernel whose programs an engine runs (ADR-962), in the
 * place of pit.c's and of rtc_read() by the linker's --wrap: the same, but that
 * a test can have them slower.
 *
 * On its guest's own time a test counts a second for each billion instructions
 * (ADR-633), and an engine needs more than a hundred for one of a program's. A
 * program that gives itself so many seconds, the number built in, is out of
 * time then before it is done. With a slower clock behind the timer, all that
 * goes by it is slower alike: the ticks, the counts between two of them, and
 * the timestamp counter, whose rate the kernel measures by them. The date, for
 * which the PC has a clock of its own, goes by the ticks as well. So the kernel
 * and its programs are on a PC that is that many times as quick, nothing in it
 * tells them otherwise, and what they only wait through costs nothing.
 */
#include "pit.h"

#include <stdbool.h>
#include <stdint.h>

#include "calendar.h"
#include "fw_cfg.h"
#include "ioport.h"
#include "panic.h"
#include "rtc.h"
#include "rtc_moment.h"
#include "scheduler.h"
#include "serial.h"

#define CHANNEL0_DATA 0x40
#define MODE_COMMAND 0x43
#define CHANNEL0_RATE_GENERATOR 0x34
#define CHANNEL0_LATCH 0x00

#define INPUT_HZ 1193182U
#define DIVISOR ((INPUT_HZ + PIT_TICK_HZ / 2) / PIT_TICK_HZ)

/* How many times slower, two digits at most: a test asks through QEMU (run_qemu_test.py). */
#define CLOCK_FILE "opt/forever95/slow_clock"
#define CLOCK_TEXT_SIZE 2U
#define SLOWEST 40U

/*
 * The counter has 16 bits, which is five times a tick's. Beyond that a tick is
 * more than one interrupt, as in a stress run (ADR-354), and each is as late as
 * the counter can have it.
 */
#define PERIOD_SLOWEST 5U

/* A FILETIME's steps. */
#define STEPS_PER_MILLISECOND 10000U

_Static_assert(DIVISOR *PERIOD_SLOWEST <= 0xFFFFU, "the longest period fits the counter");

static uint32_t slower = 1;

/* The divisor of a clock that is not slower, which is all that anybody else hears of. */
static uint32_t current_divisor = DIVISOR;

static uint32_t reads;

/* The date as the PC's clock had it when it was first asked for, and the ticks then. */
static uint64_t first_date;
static uint32_t first_milliseconds;

void __wrap_pit_init(void);
void __wrap_pit_set_rate(uint32_t factor);
uint32_t __wrap_pit_elapsed(uint32_t *divisor);
uint32_t __wrap_pit_divisor(void);
uint32_t __wrap_pit_reads(void);
bool __real_rtc_read(RtcTime *time_out);
bool __wrap_rtc_read(RtcTime *time_out);

void __wrap_pit_init(void)
{
    uint8_t text[CLOCK_TEXT_SIZE];
    uint32_t length = fw_cfg_read_file(CLOCK_FILE, text, sizeof(text));
    uint32_t asked = 0;

    for (uint32_t i = 0; i < length && text[i] >= '0' && text[i] <= '9'; i++) {
        asked = asked * 10U + (uint32_t) (text[i] - '0');
    }
    if (asked <= 1 || asked > SLOWEST) {
        __wrap_pit_set_rate(1);
        return;
    }

    slower = asked;
    scheduler_set_stress((slower + PERIOD_SLOWEST - 1U) / PERIOD_SLOWEST);
    serial_write("CLOCK: times slower=");
    serial_write_dec(slower);
    serial_putc('\n');
}

void __wrap_pit_set_rate(uint32_t factor)
{
    current_divisor = DIVISOR / (factor == 0 || factor > PIT_STRESS_MAX ? 1U : factor);

    uint32_t divisor = current_divisor * slower;

    if (divisor > 0xFFFFU) {
        panic("a tick of too few interrupts for a clock as slow as this");
    }
    ioport_outb(MODE_COMMAND, CHANNEL0_RATE_GENERATOR);
    ioport_outb(CHANNEL0_DATA, (uint8_t) (divisor & 0xFF));
    ioport_outb(CHANNEL0_DATA, (uint8_t) (divisor >> 8));
}

uint32_t __wrap_pit_elapsed(uint32_t *divisor)
{
    reads++;
    ioport_outb(MODE_COMMAND, CHANNEL0_LATCH);

    uint32_t low = ioport_inb(CHANNEL0_DATA);
    uint32_t count = low | (uint32_t) ioport_inb(CHANNEL0_DATA) << 8;
    uint32_t whole = current_divisor * slower;

    *divisor = current_divisor;

    return count == 0 || count > whole ? 0 : (whole - count) / slower;
}

uint32_t __wrap_pit_divisor(void)
{
    return current_divisor;
}

uint32_t __wrap_pit_reads(void)
{
    return reads;
}

static bool take_first_date(void)
{
    RtcTime time;

    if (!__real_rtc_read(&time)) {
        return false;
    }

    const CalendarTime moment = {time.year, time.month,  0,           time.day,
                                 time.hour, time.minute, time.second, time.millisecond};

    first_milliseconds = scheduler_milliseconds();

    return calendar_to_filetime(&moment, &first_date);
}

bool __wrap_rtc_read(RtcTime *time_out)
{
    CalendarTime moment;

    if (slower == 1) {
        return __real_rtc_read(time_out);
    }
    if (first_date == 0 && !take_first_date()) {
        return false;
    }

    uint32_t since = scheduler_milliseconds() - first_milliseconds;

    if (!calendar_from_filetime(first_date + (uint64_t) since * STEPS_PER_MILLISECOND, &moment)) {
        return false;
    }
    *time_out = (RtcTime) {.year = (uint16_t) moment.year,
                           .month = (uint8_t) moment.month,
                           .day = (uint8_t) moment.day,
                           .hour = (uint8_t) moment.hour,
                           .minute = (uint8_t) moment.minute,
                           .second = (uint8_t) moment.second,
                           .millisecond = (uint16_t) moment.milliseconds};
    rtc_to_last_tick(time_out);

    return true;
}
