/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A timed wait for one channel inside an entry point (ADR-572): while it
 * answers its asker's call, the waiter has the Sound Blaster 16 raise its
 * interrupt, and a wait for the asker's channel passes its time all the
 * same, the interrupt left for later; the wait for the interrupt then takes
 * it at once. A second interrupt raised is waited for and taken, and a third
 * wait, with nothing raised, passes its time. No interrupt taken by a wait
 * reaches notified() after the call.
 */

#include <stdbool.h>
#include <stdint.h>

#include "forever95/wait_channel.h"
#include "microkit.h"
#include "test_print.h"

#define DSP_RESET 0x6U
#define DSP_READ 0xAU
#define DSP_WRITE 0xCU
#define DSP_READ_STATUS 0xEU
#define DSP_READY 0x80U
#define DSP_RESET_ANSWER 0xAAU
#define DSP_RAISE_8BIT 0xF2U
#define DSP_TRIES 100000U

/* The channel its asker calls it on, which nobody notifies. */
#define ASKER 0U

uintptr_t card_id;
uintptr_t card_base;
uintptr_t irq;

static bool card_present;

static uint8_t card_read(uint32_t offset)
{
    return (uint8_t) microkit_x86_ioport_read_8((microkit_ioport) card_id, card_base + offset);
}

static void card_write(uint32_t offset, uint8_t value)
{
    microkit_x86_ioport_write_8((microkit_ioport) card_id, card_base + offset, value);
}

static void raise_interrupt(void)
{
    for (uint32_t i = 0; i < DSP_TRIES; i++) {
        if ((card_read(DSP_WRITE) & DSP_READY) == 0) {
            card_write(DSP_WRITE, DSP_RAISE_8BIT);
            return;
        }
    }
}

/* The card's 8-bit interrupt is acknowledged by reading its status, then the line. */
static void take_interrupt(void)
{
    (void) card_read(DSP_READ_STATUS);
    microkit_irq_ack((microkit_channel) irq);
}

static void say(const char *what, uint32_t value)
{
    microkit_dbg_puts(what);
    test_print_number(value);
    microkit_dbg_puts("\n");
}

void init(void)
{
    card_write(DSP_RESET, 1);
    for (uint32_t i = 0; i < 8U; i++) {
        (void) card_read(DSP_RESET);
    }
    card_write(DSP_RESET, 0);
    for (uint32_t i = 0; i < DSP_TRIES; i++) {
        if ((card_read(DSP_READ_STATUS) & DSP_READY) != 0) {
            card_present = card_read(DSP_READ) == DSP_RESET_ANSWER;
            break;
        }
    }
    if (!card_present) {
        microkit_dbg_puts("no Sound Blaster\n");
    }
}

microkit_msginfo protected(microkit_channel ch, microkit_msginfo msginfo)
{
    (void) ch;
    (void) msginfo;

    if (card_present) {
        raise_interrupt();
        say("other channel ", forever95_wait_channel(ASKER, 50) ? 1U : 0U);
        say("interrupt kept ", forever95_wait_channel((unsigned int) irq, 1000) ? 1U : 0U);
        take_interrupt();
        raise_interrupt();
        say("interrupt ", forever95_wait_channel((unsigned int) irq, 1000) ? 1U : 0U);
        take_interrupt();
        say("nothing more ", forever95_wait_channel((unsigned int) irq, 50) ? 1U : 0U);
    }

    return microkit_msginfo_new(0, 0);
}

void notified(microkit_channel ch)
{
    say("notified in the loop ", ch);
}
