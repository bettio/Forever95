/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The clock chip and its memory (ADR-371). What a Windows 95 DOS box reads
 * at these ports is not measured yet: that it reads the PC's own chip, as
 * here, is PROVISIONAL. The chip's three interrupts, IRQ 8, are not built,
 * so no flag of theirs is ever up.
 */
#include "cmos.h"

#include <stddef.h>

#define PORT_INDEX 0x70U
#define PORT_DATA 0x71U
/* The index's top bit holds the PC's NMI back. */
#define INDEX_MASK 0x7FU
#define NOTHING 0xFFU

/* The clock's registers, and the four that say how it runs. */
#define SECOND 0x00U
#define MINUTE 0x02U
#define HOUR 0x04U
#define WEEKDAY 0x06U
#define DAY 0x07U
#define MONTH 0x08U
#define YEAR 0x09U
#define STATUS_A 0x0AU
#define STATUS_B 0x0BU
#define STATUS_C 0x0CU
#define STATUS_D 0x0DU
#define CENTURY 0x32U

/* A: its crystal's divider and its usual rate, as a BIOS sets them; the time about to change. */
#define RATES 0x26U
#define CHANGING 0x80U
/*
 * The time goes by the PC's ticks, five or six hundredths each (ADR-356): in
 * every second one of them lies here, so a program that polls sees the bit.
 * On a chip it is up for 2 ms.
 */
#define LAST_TICK 94U
/* B: 24 hours, in BCD. A program may ask for another form and reads here that it has not got it. */
#define FORM 0x02U
#define FORM_BITS 0x06U
/* D: the battery is good. */
#define VALID 0x80U

/* The BIOS's bytes. */
#define FLOPPIES 0x10U
#define FLOPPY_1440 0x40U
#define EQUIPMENT 0x14U
#define EQUIPMENT_VALUE 0x27U /* the low byte of 40:10 (bios.c) */
#define BASE_MEMORY 0x15U
#define BASE_KILOBYTES 640U
#define EXTENDED_SET 0x17U
#define EXTENDED_FOUND 0x30U
#define SUM_HIGH 0x2EU
#define SUM_LOW 0x2FU
#define SUM_FIRST 0x10U
#define MEGABYTE_KILOBYTES 1024U
#define WORD_MAX 0xFFFFU

static uint8_t bcd(uint32_t value)
{
    return (uint8_t) ((value / 10U % 10U) << 4 | value % 10U);
}

static void put_word(Cmos *cmos, uint32_t at, uint32_t value)
{
    cmos->bytes[at] = (uint8_t) (value & 0xFFU);
    cmos->bytes[at + 1U] = (uint8_t) (value >> 8);
}

void cmos_start(Cmos *cmos, const DosOs *os, void *os_context, uint32_t extended_kilobytes)
{
    uint32_t extended = (extended_kilobytes + MEGABYTE_KILOBYTES - 1U) & ~(MEGABYTE_KILOBYTES - 1U);
    uint32_t sum = 0;

    cmos->os = os;
    cmos->os_context = os_context;
    cmos->index = STATUS_D;
    for (uint32_t at = 0; at < CMOS_BYTES; at++) {
        cmos->bytes[at] = 0;
    }
    if (extended > WORD_MAX) {
        extended = WORD_MAX;
    }
    cmos->bytes[STATUS_A] = RATES;
    cmos->bytes[STATUS_B] = FORM;
    cmos->bytes[STATUS_D] = VALID;
    cmos->bytes[FLOPPIES] = FLOPPY_1440;
    cmos->bytes[EQUIPMENT] = EQUIPMENT_VALUE;
    put_word(cmos, BASE_MEMORY, BASE_KILOBYTES);
    put_word(cmos, EXTENDED_SET, extended);
    put_word(cmos, EXTENDED_FOUND, extended);
    for (uint32_t at = SUM_FIRST; at < SUM_HIGH; at++) {
        sum += cmos->bytes[at];
    }
    cmos->bytes[SUM_HIGH] = (uint8_t) (sum >> 8);
    cmos->bytes[SUM_LOW] = (uint8_t) (sum & 0xFFU);
}

bool cmos_port_in(const Cmos *cmos, uint16_t port, uint8_t *value_out)
{
    DosTime now = {.day = 1, .month = 1};

    if (port == PORT_INDEX) {
        *value_out = NOTHING;
        return true;
    }
    if (port != PORT_DATA) {
        return false;
    }
    *value_out = cmos->bytes[cmos->index];
    if ((cmos->index > STATUS_A && cmos->index != CENTURY) || cmos->os->local_time == NULL) {
        return true;
    }
    cmos->os->local_time(cmos->os_context, &now);
    switch (cmos->index) {
    case SECOND:
        *value_out = bcd(now.second);
        break;
    case MINUTE:
        *value_out = bcd(now.minute);
        break;
    case HOUR:
        *value_out = bcd(now.hour);
        break;
    case WEEKDAY:
        *value_out = (uint8_t) (now.weekday + 1U);
        break;
    case DAY:
        *value_out = bcd(now.day);
        break;
    case MONTH:
        *value_out = bcd(now.month);
        break;
    case YEAR:
        *value_out = bcd(now.year % 100U);
        break;
    case CENTURY:
        *value_out = bcd(now.year / 100U);
        break;
    case STATUS_A:
        if (now.hundredths >= LAST_TICK) {
            *value_out |= CHANGING;
        }
        break;
    /* The alarm's. */
    default:
        break;
    }

    return true;
}

bool cmos_port_out(Cmos *cmos, uint16_t port, uint8_t value)
{
    if (port == PORT_INDEX) {
        cmos->index = value & INDEX_MASK;
        return true;
    }
    if (port != PORT_DATA) {
        return false;
    }
    switch (cmos->index) {
    case STATUS_A:
        value &= (uint8_t) ~CHANGING;
        break;
    case STATUS_B:
        value = (uint8_t) ((value & ~FORM_BITS) | FORM);
        break;
    case STATUS_C:
    case STATUS_D:
        return true;
    default:
        break;
    }
    cmos->bytes[cmos->index] = value;

    return true;
}
