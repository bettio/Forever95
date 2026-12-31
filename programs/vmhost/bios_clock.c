/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "bios_clock.h"

#include <stddef.h>

/* 1,193,182 Hz / 65,536 a tick, for a millisecond, scaled by 2^27. */
#define TICK_SCALE 2443629U
#define TICK_SHIFT 27U
/* A tick is 54 whole milliseconds and so many 65,536ths of one. */
#define TICK_MILLISECONDS 54U
#define TICK_FRACTION 60659U
#define DAY_HUNDREDTHS 8640000U

uint32_t bios_ticks_of(uint32_t milliseconds)
{
    return (uint32_t) (((uint64_t) milliseconds * TICK_SCALE) >> TICK_SHIFT);
}

uint32_t bios_ticks_at(const DosTime *time)
{
    return bios_ticks_of(((time->hour * 60UL + time->minute) * 60UL + time->second) * 1000UL +
                         time->hundredths * 10UL);
}

/* The first hundredth of a second within the tick, so that the count is the same again there. */
void bios_time_of(uint32_t ticks, DosTime *time)
{
    uint32_t count = ticks % BIOS_DAY_TICKS;
    uint32_t milliseconds = count * TICK_MILLISECONDS + (count >> 16) * TICK_FRACTION +
                            (((count & 0xFFFFU) * TICK_FRACTION) >> 16);
    uint32_t hundredths = milliseconds / 10U + 1U;

    if (hundredths >= DAY_HUNDREDTHS) {
        hundredths = DAY_HUNDREDTHS - 1U;
    }
    time->hundredths = (uint8_t) (hundredths % 100U);
    time->second = (uint8_t) (hundredths / 100U % 60U);
    time->minute = (uint8_t) (hundredths / 6000U % 60U);
    time->hour = (uint8_t) (hundredths / 360000U);
}

static uint8_t bcd(uint32_t value)
{
    return (uint8_t) ((((value / 10U) % 10U) << 4) | (value % 10U));
}

static void set_word(uint32_t *reg, uint16_t value)
{
    *reg = (*reg & 0xFFFF0000U) | value;
}

/* The chip's answers: AH 0 and CF clear, as a BIOS's. */
static void answer(GuestRegs *regs, uint8_t ch, uint8_t cl, uint8_t dh, uint8_t dl)
{
    set_word(&regs->ecx, (uint16_t) ((ch << 8) | cl));
    set_word(&regs->edx, (uint16_t) ((dh << 8) | dl));
    regs->eax &= 0xFFFF00FFU;
    regs->eflags &= ~(uint32_t) CPU_FLAG_CARRY;
}

bool bios_clock_call(const DosOs *os, void *context, GuestRegs *regs)
{
    uint8_t function = (uint8_t) (regs->eax >> 8);
    bool counted = function == 0x00 && os->tick_count != NULL;
    DosTime now = {0};
    uint32_t ticks;

    if (!counted && os->local_time != NULL) {
        os->local_time(context, &now);
    }
    switch (function) {
    case 0x00:
        ticks = counted ? os->tick_count(context) : bios_ticks_at(&now);
        set_word(&regs->ecx, (uint16_t) (ticks >> 16));
        set_word(&regs->edx, (uint16_t) ticks);
        regs->eax &= 0xFFFFFF00U;
        return true;
    case 0x01:
        bios_time_of((regs->ecx & 0xFFFFU) << 16 | (regs->edx & 0xFFFFU), &now);
        if (os->time_set != NULL) {
            (void) os->time_set(context, &now);
        }
        return true;
    case 0x02:
        answer(regs, bcd(now.hour), bcd(now.minute), bcd(now.second), 0);
        return true;
    case 0x04:
        answer(regs, bcd(now.year / 100U), bcd(now.year % 100U), bcd(now.month), bcd(now.day));
        return true;
    /*
     * Setting the chip is taken and kept nowhere: it says the PC's time. On
     * Windows 95 it keeps a time of its own then, and DOS's does not follow.
     */
    case 0x03:
    case 0x05:
        regs->eax &= 0xFFFF00FFU;
        regs->eflags &= ~(uint32_t) CPU_FLAG_CARRY;
        return true;
    default:
        return false;
    }
}
