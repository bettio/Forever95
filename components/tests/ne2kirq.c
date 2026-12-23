/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A component given an NE2000's ports and its interrupt, on the line an
 * RTL8139 has too (ADR-690). The card raises it when two bytes have been
 * read from its memory. The first is raised in init(), which then stays a
 * tenth of a second with the card holding the line, while only the other
 * card's component runs. Whoever kicks is told once that one is dealt with.
 * Kicked, it raises one more, says so, stays as long again and ends: the card
 * still holds the line, and only the other component has acknowledged the
 * interrupt.
 */

#include <stdbool.h>
#include <stdint.h>

#include "forever95/wait_channel.h"
#include "microkit.h"
#include "test_print.h"

#define COMMAND 0x00U
#define COMMAND_STOP 0x01U
#define COMMAND_START 0x02U
#define COMMAND_READ 0x08U
#define COMMAND_NO_TRANSFER 0x20U
#define INTERRUPT_STATUS 0x07U
#define ADDRESS_LOW 0x08U
#define ADDRESS_HIGH 0x09U
#define COUNT_LOW 0x0AU
#define COUNT_HIGH 0x0BU
#define DATA_CONFIGURATION 0x0EU
#define DATA_BY_WORDS 0x49U
#define INTERRUPT_MASK 0x0FU
#define INTERRUPT_TRANSFER 0x40U
#define DATA_PORT 0x10U
#define RESET_PORT 0x1FU

/* Where the card's own memory starts, the high byte of its address. */
#define MEMORY_HIGH 0x40U

#define KICK 0U
#define STAY_MS 100U
/* No component call has this number, so the kernel ends whoever makes it. */
#define NO_SUCH_CALL 0xFFFFFFFFU

/* Written by the start list, and the port and the line by the kernel. */
uintptr_t card_id;
uintptr_t card_base;
uintptr_t irq;
uintptr_t irq_line;

static uint32_t interrupts;

static void card_write(uint32_t offset, uint8_t value)
{
    microkit_x86_ioport_write_8((microkit_ioport) card_id, card_base + offset, value);
}

static uint8_t card_read(uint32_t offset)
{
    return (uint8_t) microkit_x86_ioport_read_8((microkit_ioport) card_id, card_base + offset);
}

static void raise_interrupt(void)
{
    card_write(COUNT_LOW, 2);
    card_write(COUNT_HIGH, 0);
    card_write(ADDRESS_LOW, 0);
    card_write(ADDRESS_HIGH, MEMORY_HIGH);
    card_write(COMMAND, COMMAND_START | COMMAND_READ);
    (void) microkit_x86_ioport_read_16((microkit_ioport) card_id, card_base + DATA_PORT);
}

void init(void)
{
    if (card_base == 0 || irq_line == 0) {
        microkit_dbg_puts("no card, or no interrupt line\n");
        return;
    }
    microkit_dbg_puts("line ");
    test_print_number((uint32_t) irq_line);
    microkit_dbg_puts("\n");

    /* A read of the reset port resets the card. */
    (void) card_read(RESET_PORT);
    card_write(COMMAND, COMMAND_STOP | COMMAND_NO_TRANSFER);
    card_write(DATA_CONFIGURATION, DATA_BY_WORDS);
    card_write(INTERRUPT_STATUS, 0xFF);
    card_write(INTERRUPT_MASK, INTERRUPT_TRANSFER);
    raise_interrupt();
    (void) forever95_wait_channel(KICK, STAY_MS);
}

void notified(microkit_channel ch)
{
    if (ch == KICK) {
        unsigned int id = NO_SUCH_CALL;

        raise_interrupt();
        microkit_notify(KICK);
        (void) forever95_wait_channel(KICK, STAY_MS);
        __asm__ __volatile__("int $0x30" : "+a"(id) : : "ecx", "edx", "memory");
        microkit_dbg_puts("the kernel let an unknown call through\n");
        return;
    }
    if (ch != irq) {
        return;
    }

    bool mine = (card_read(INTERRUPT_STATUS) & INTERRUPT_TRANSFER) != 0;

    if (mine) {
        interrupts++;
        microkit_dbg_puts("interrupt ");
        test_print_number(interrupts);
        microkit_dbg_puts("\n");
        card_write(INTERRUPT_STATUS, INTERRUPT_TRANSFER);
    }
    microkit_irq_ack(ch);
    if (mine) {
        microkit_notify(KICK);
    }
}
