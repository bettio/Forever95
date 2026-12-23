/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "rtc.h"

#include <stddef.h>

#include "cpu.h"
#include "ioport.h"
#include "irq.h"
#include "rtc_moment.h"

/* Selecting a register through port 0x70 with bit 7 clear leaves NMIs enabled. */
#define CMOS_INDEX 0x70
#define CMOS_DATA 0x71

#define CMOS_SECONDS 0x00
#define CMOS_MINUTES 0x02
#define CMOS_HOURS 0x04
#define CMOS_DAY 0x07
#define CMOS_MONTH 0x08
#define CMOS_YEAR 0x09
#define CMOS_STATUS_A 0x0A
#define CMOS_STATUS_B 0x0B
#define CMOS_STATUS_C 0x0C
/* Not in the original MC146818; the ACPI tables name 0x32, which is where QEMU keeps it. */
#define CMOS_CENTURY 0x32

#define CMOS_UPDATE_IN_PROGRESS 0x80
#define CMOS_24_HOUR 0x02
#define CMOS_BINARY 0x04
#define CMOS_HOUR_PM 0x80

/* Status B asks for an interrupt; reading status C says which came and ends the request. */
#define CMOS_UPDATE_INTERRUPT 0x10
#define CMOS_PERIODIC_INTERRUPT 0x40
#define CMOS_UPDATE_ENDED 0x10

/* An update lasts under 2 ms; this many polls is far longer on any machine. */
#define RTC_UPDATE_POLLS 1000000U
#define RTC_READ_ATTEMPTS 8U

typedef struct RtcRegisters
{
    uint8_t second;
    uint8_t minute;
    uint8_t hour;
    uint8_t day;
    uint8_t month;
    uint8_t year;
    uint8_t century;
} RtcRegisters;

static rtc_timer_t timer_milliseconds;

/* The last second the chip said had begun, or the one taken for it since. */
static RtcSecond began;

/* One step each: the top half chooses registers too. */
static uint8_t cmos_read(uint8_t reg)
{
    uint32_t flags = cpu_interrupts_save();

    ioport_outb(CMOS_INDEX, reg);
    uint8_t value = ioport_inb(CMOS_DATA);

    cpu_interrupts_restore(flags);

    return value;
}

static void cmos_write(uint8_t reg, uint8_t value)
{
    uint32_t flags = cpu_interrupts_save();

    ioport_outb(CMOS_INDEX, reg);
    ioport_outb(CMOS_DATA, value);
    cpu_interrupts_restore(flags);
}

static void wait_out_update(void)
{
    for (uint32_t poll = 0; poll < RTC_UPDATE_POLLS; poll++) {
        if ((cmos_read(CMOS_STATUS_A) & CMOS_UPDATE_IN_PROGRESS) == 0) {
            return;
        }
    }
}

uint8_t rtc_seconds_raw(void)
{
    wait_out_update();

    return cmos_read(CMOS_SECONDS);
}

static void read_registers(RtcRegisters *registers)
{
    wait_out_update();
    registers->second = cmos_read(CMOS_SECONDS);
    registers->minute = cmos_read(CMOS_MINUTES);
    registers->hour = cmos_read(CMOS_HOURS);
    registers->day = cmos_read(CMOS_DAY);
    registers->month = cmos_read(CMOS_MONTH);
    registers->year = cmos_read(CMOS_YEAR);
    registers->century = cmos_read(CMOS_CENTURY);
}

static bool same_registers(const RtcRegisters *left, const RtcRegisters *right)
{
    return left->second == right->second && left->minute == right->minute &&
           left->hour == right->hour && left->day == right->day && left->month == right->month &&
           left->year == right->year && left->century == right->century;
}

static uint8_t from_bcd(uint8_t value)
{
    return (uint8_t) ((value >> 4) * 10U + (value & 0x0FU));
}

static void decode(const RtcRegisters *registers, uint8_t status_b, RtcTime *time)
{
    bool binary = (status_b & CMOS_BINARY) != 0;
    bool pm = (status_b & CMOS_24_HOUR) == 0 && (registers->hour & CMOS_HOUR_PM) != 0;
    uint8_t hour = (uint8_t) (registers->hour & ~CMOS_HOUR_PM);
    uint8_t century = binary ? registers->century : from_bcd(registers->century);
    uint8_t year = binary ? registers->year : from_bcd(registers->year);

    time->second = binary ? registers->second : from_bcd(registers->second);
    time->minute = binary ? registers->minute : from_bcd(registers->minute);
    time->day = binary ? registers->day : from_bcd(registers->day);
    time->month = binary ? registers->month : from_bcd(registers->month);
    hour = binary ? hour : from_bcd(hour);

    /* In 12-hour mode the hours run 12, 1 ... 11, with the top bit for PM. */
    if ((status_b & CMOS_24_HOUR) == 0) {
        hour = (uint8_t) (hour % 12U + (pm ? 12U : 0U));
    }
    time->hour = hour;

    /* A clock without the century register answers 0 or junk there. */
    if (century == 19 || century == 20) {
        time->year = (uint16_t) (century * 100U + year);
    } else {
        time->year = (uint16_t) (year < 80U ? 2000U + year : 1900U + year);
    }
}

/* The second the chip shows began when the timer said @p at. */
static void second_began(uint32_t at)
{
    uint8_t second = cmos_read(CMOS_SECONDS);

    began.at = at;
    began.second = (cmos_read(CMOS_STATUS_B) & CMOS_BINARY) != 0 ? second : from_bcd(second);
}

/*
 * A second has begun: which, and when by the timer. Told once and not asked
 * again until the two disagree, the chip is quiet from here on.
 */
static void update_ended(uint32_t line, void *context, const TrapFrame *frame)
{
    (void) line;
    (void) context;
    (void) frame;

    if ((cmos_read(CMOS_STATUS_C) & CMOS_UPDATE_ENDED) == 0) {
        return;
    }

    second_began(timer_milliseconds());
    cmos_write(CMOS_STATUS_B, (uint8_t) (cmos_read(CMOS_STATUS_B) & ~CMOS_UPDATE_INTERRUPT));
}

/*
 * The updates nobody asked to hear of have left their mark in status C, which
 * would interrupt at once and in mid-second, so it is read first; not so while
 * an answer is on its way, which that would take back.
 */
static void ask_for_second(void)
{
    uint32_t flags = cpu_interrupts_save();
    uint8_t status_b = cmos_read(CMOS_STATUS_B);

    if ((status_b & CMOS_UPDATE_INTERRUPT) == 0) {
        (void) cmos_read(CMOS_STATUS_C);
        cmos_write(CMOS_STATUS_B, (uint8_t) (status_b | CMOS_UPDATE_INTERRUPT));
    }
    cpu_interrupts_restore(flags);
}

void rtc_init(rtc_timer_t timer)
{
    timer_milliseconds = timer;
    irq_register(RTC_IRQ_LINE, update_ended, NULL);
    irq_unmask(RTC_IRQ_LINE);

    /* Whoever ran before may have left the chip interrupting. */
    cmos_write(CMOS_STATUS_B, (uint8_t) (cmos_read(CMOS_STATUS_B) &
                                         ~(CMOS_UPDATE_INTERRUPT | CMOS_PERIODIC_INTERRUPT)));
    second_began(timer_milliseconds() - RTC_TICK_MS);
    ask_for_second();
}

/*
 * The chip's crystal and the timer's drift apart, and a machine that was
 * stopped loses the timer's count but not the chip's: where the two put this
 * moment in different seconds, the chip is asked anew.
 */
static uint16_t into_second(uint8_t second)
{
    bool agrees;
    uint32_t flags = cpu_interrupts_save();
    uint32_t into = rtc_into_second(&began, second, timer_milliseconds(), &agrees);

    cpu_interrupts_restore(flags);
    if (!agrees) {
        ask_for_second();
    }

    return (uint16_t) into;
}

bool rtc_read(RtcTime *time_out)
{
    RtcRegisters first;
    RtcRegisters second;

    /* Two reads that agree did not straddle an update. */
    read_registers(&first);
    for (uint32_t attempt = 0; attempt < RTC_READ_ATTEMPTS; attempt++) {
        read_registers(&second);
        if (same_registers(&first, &second)) {
            decode(&second, cmos_read(CMOS_STATUS_B), time_out);
            time_out->millisecond = into_second(time_out->second);
            rtc_to_last_tick(time_out);
            return true;
        }
        first = second;
    }

    return false;
}
