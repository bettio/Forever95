/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A component given the Sound Blaster 16's ports and its interrupt
 * (ADR-380). The card raises its 8-bit interrupt when asked to (DSP command
 * F2h), and each one comes as a notification on the interrupt's channel. The
 * first is asked for in init(), before the kernel lets the line through,
 * which it does when the component first waits. Each is acknowledged at the
 * card, then to the kernel, and the next asked for; the fourth is left
 * unacknowledged, so the fifth, which the card raises meanwhile, comes only
 * when the kick has the component acknowledge the fourth. Last, holding its
 * line, it acknowledges the kick's channel straight through the gate: the
 * kernel takes an acknowledgement only on the channel of the component's own
 * interrupt, so it ends the component, and what it would say after never
 * comes.
 */

#include <stdbool.h>
#include <stdint.h>

#include "forever95/component_abi.h"
#include "microkit.h"
#include "test_print.h"

#define DSP_RESET 0x6U
#define DSP_READ 0xAU
#define DSP_WRITE 0xCU
/* Read, it also acknowledges the card's 8-bit interrupt. */
#define DSP_READ_STATUS 0xEU
#define DSP_READY 0x80U
#define DSP_RESET_ANSWER 0xAAU
#define DSP_VERSION 0xE1U
#define DSP_RAISE_8BIT 0xF2U
#define DSP_TRIES 100000U

#define KICK 0U
#define LEFT_UNACKNOWLEDGED 4U
#define LAST 5U

/* Written by the start list from its setvars. */
uintptr_t card_id;
uintptr_t card_base;
uintptr_t irq;

static uint32_t interrupts;

static uint8_t card_read(uint32_t offset)
{
    return (uint8_t) microkit_x86_ioport_read_8((microkit_ioport) card_id, card_base + offset);
}

static void card_write(uint32_t offset, uint8_t value)
{
    microkit_x86_ioport_write_8((microkit_ioport) card_id, card_base + offset, value);
}

static bool dsp_write(uint8_t value)
{
    for (uint32_t i = 0; i < DSP_TRIES; i++) {
        if ((card_read(DSP_WRITE) & DSP_READY) == 0) {
            card_write(DSP_WRITE, value);
            return true;
        }
    }

    return false;
}

static int32_t dsp_read(void)
{
    for (uint32_t i = 0; i < DSP_TRIES; i++) {
        if ((card_read(DSP_READ_STATUS) & DSP_READY) != 0) {
            return card_read(DSP_READ);
        }
    }

    return -1;
}

void init(void)
{
    card_write(DSP_RESET, 1);
    /* The card wants the reset held for 3 microseconds; a port read takes about one. */
    for (uint32_t i = 0; i < 8U; i++) {
        (void) card_read(DSP_RESET);
    }
    card_write(DSP_RESET, 0);
    if (dsp_read() != DSP_RESET_ANSWER || !dsp_write(DSP_VERSION)) {
        microkit_dbg_puts("no Sound Blaster\n");
        return;
    }

    int32_t major = dsp_read();
    int32_t minor = dsp_read();

    microkit_dbg_puts("Sound Blaster DSP ");
    test_print_number((uint32_t) major);
    microkit_dbg_puts(minor < 10 ? ".0" : ".");
    test_print_number((uint32_t) minor);
    microkit_dbg_puts("\n");
    dsp_write(DSP_RAISE_8BIT);
}

void notified(microkit_channel ch)
{
    if (ch == KICK) {
        microkit_dbg_puts("kicked after ");
        test_print_number(interrupts);
        microkit_dbg_puts(" interrupts\n");
        microkit_irq_ack((microkit_channel) irq);
        return;
    }
    if (ch != irq) {
        return;
    }

    (void) card_read(DSP_READ_STATUS);
    interrupts++;
    microkit_dbg_puts("interrupt ");
    test_print_number(interrupts);
    microkit_dbg_puts("\n");
    if (interrupts == LAST) {
        unsigned int id = COMPONENT_CALL_IRQ_ACK;
        unsigned int channel = KICK;

        __asm__ __volatile__("int $0x30" : "+a"(id), "+c"(channel) : : "edx", "memory");
        microkit_dbg_puts("the kernel let the kick's acknowledgement through\n");
        return;
    }
    dsp_write(DSP_RAISE_8BIT);
    if (interrupts != LEFT_UNACKNOWLEDGED) {
        microkit_irq_ack((microkit_channel) irq);
    }
}
