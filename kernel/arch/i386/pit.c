/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "pit.h"

#include "ioport.h"

#define CHANNEL0_DATA 0x40
#define MODE_COMMAND 0x43

/* Channel 0, low byte then high byte, mode 2 (rate generator), binary. */
#define CHANNEL0_RATE_GENERATOR 0x34

/* The 8254's input clock on a PC, in Hz. */
#define INPUT_HZ 1193182U

/* Rounded to the nearest count, so the rate is as close to the nominal one as it gets. */
#define DIVISOR ((INPUT_HZ + PIT_TICK_HZ / 2) / PIT_TICK_HZ)

_Static_assert(DIVISOR > 1 && DIVISOR <= 0xFFFF, "the divisor fits the 16-bit counter");

_Static_assert(DIVISOR / PIT_STRESS_MAX > 1, "the fastest stress rate still divides");

/* The divisor channel 0 counts down from, as pit_set_rate last set it. */
static uint32_t current_divisor = DIVISOR;

/* pit_elapsed's reads of channel 0. */
static uint32_t reads;

void pit_init(void)
{
    pit_set_rate(1);
}

void pit_set_rate(uint32_t factor)
{
    uint32_t divisor = DIVISOR / (factor == 0 || factor > PIT_STRESS_MAX ? 1U : factor);

    current_divisor = divisor;

    ioport_outb(MODE_COMMAND, CHANNEL0_RATE_GENERATOR);
    ioport_outb(CHANNEL0_DATA, (uint8_t) (divisor & 0xFF));
    ioport_outb(CHANNEL0_DATA, (uint8_t) (divisor >> 8));
}

/* Channel 0, latched: the next two reads of its port are the count at the latch. */
#define CHANNEL0_LATCH 0x00

uint32_t pit_elapsed(uint32_t *divisor)
{
    reads++;
    ioport_outb(MODE_COMMAND, CHANNEL0_LATCH);

    uint32_t low = ioport_inb(CHANNEL0_DATA);
    uint32_t count = low | (uint32_t) ioport_inb(CHANNEL0_DATA) << 8;

    *divisor = current_divisor;

    return count == 0 || count > current_divisor ? 0 : current_divisor - count;
}

uint32_t pit_divisor(void)
{
    return current_divisor;
}

uint32_t pit_reads(void)
{
    return reads;
}
