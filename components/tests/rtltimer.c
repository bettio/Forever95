/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A component given an RTL8139's ports and, through them, its interrupt
 * (ADR-690). The card's own timer raises it, so no network is needed, and
 * the card holds its line until the timer's bit in its status is cleared.
 * The first interrupt is acknowledged to the kernel with the card holding
 * the line, so it comes again as the second; the third is a new one, after
 * which the card is quiet. On a line it shares it says so to whoever kicks it,
 * and a kick asks for a fourth. There it is told of the other card's interrupts
 * too, which it says once, once more when they never stop, and how many they
 * were when it is kicked.
 */

#include <stdint.h>

#include "microkit.h"
#include "test_print.h"

#define COMMAND 0x37U
#define COMMAND_RESET 0x10U
#define INTERRUPT_MASK 0x3CU
#define INTERRUPT_STATUS 0x3EU
#define INTERRUPT_TIMER 0x4000U
/* The timer counts the bus's clock, 33 MHz, from any write to it. */
#define TIMER 0x48U
#define TIMER_INTERRUPT 0x54U
#define TIMER_ONE_MS 33000U

#define RESET_TRIES 100000U

#define LEFT_RAISED 1U
#define ONE_MORE 2U
#define THEN_QUIET 3U
/* No other card interrupts this often in the time a test takes. */
#define WITHOUT_END 100U

/* Written by the start list, and the port and the line by the kernel. */
uintptr_t card_id;
uintptr_t card_base;
uintptr_t irq;
uintptr_t irq_line;
/* The kick's channel, which only the shared line's description has. */
uintptr_t kick;

static uint32_t interrupts;
static uint32_t others;

static void say(const char *what, uint32_t value)
{
    microkit_dbg_puts(what);
    test_print_number(value);
    microkit_dbg_puts("\n");
}

/* The line acknowledged once more says that the card starts, which keeps a run going (ADR-385). */
static void start_timer(void)
{
    microkit_x86_ioport_write_32((microkit_ioport) card_id, card_base + TIMER, 0);
    microkit_irq_ack((microkit_channel) irq);
}

void init(void)
{
    microkit_ioport card = (microkit_ioport) card_id;

    if (card_base == 0) {
        microkit_dbg_puts("no card\n");
        return;
    }
    if (irq_line == 0) {
        microkit_dbg_puts("no interrupt line\n");
        return;
    }
    say("line ", (uint32_t) irq_line);

    microkit_x86_ioport_write_8(card, card_base + COMMAND, COMMAND_RESET);
    for (uint32_t i = 0; i < RESET_TRIES; i++) {
        if ((microkit_x86_ioport_read_8(card, card_base + COMMAND) & COMMAND_RESET) == 0) {
            break;
        }
    }
    microkit_x86_ioport_write_32(card, card_base + TIMER_INTERRUPT, TIMER_ONE_MS);
    microkit_x86_ioport_write_16(card, card_base + INTERRUPT_MASK, INTERRUPT_TIMER);
    start_timer();
}

static void take_interrupt(void)
{
    microkit_ioport card = (microkit_ioport) card_id;
    seL4_Word status = microkit_x86_ioport_read_16(card, card_base + INTERRUPT_STATUS);

    if ((status & INTERRUPT_TIMER) == 0) {
        others++;
        if (others == 1U) {
            microkit_dbg_puts("told of an interrupt that is not its card's\n");
        } else if (others == WITHOUT_END) {
            microkit_dbg_puts("told of interrupts without end\n");
        }
        microkit_irq_ack((microkit_channel) irq);
        return;
    }

    interrupts++;
    say("interrupt ", interrupts);
    if (interrupts != LEFT_RAISED) {
        microkit_x86_ioport_write_16(card, card_base + INTERRUPT_STATUS, INTERRUPT_TIMER);
    }
    if (interrupts == ONE_MORE) {
        start_timer();
        return;
    }
    microkit_irq_ack((microkit_channel) irq);
    if (kick != 0 && interrupts == THEN_QUIET) {
        microkit_notify((microkit_channel) kick);
    }
}

void notified(microkit_channel ch)
{
    if (ch == irq) {
        take_interrupt();
    } else if (ch == kick) {
        say("kicked after interrupt ", interrupts);
        say("others' interrupts it was told of: ", others);
        start_timer();
    }
}
