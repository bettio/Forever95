/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "pic.h"

#include "cpu.h"
#include "ioport.h"

#define MASTER_COMMAND 0x20
#define MASTER_DATA 0x21
#define SLAVE_COMMAND 0xA0
#define SLAVE_DATA 0xA1

/* ICW1: edge triggered, cascaded, ICW4 follows. */
#define ICW1_INIT_WITH_ICW4 0x11

/* ICW3: the slave hangs off the master's IRQ 2. */
#define ICW3_MASTER_SLAVE_ON_IRQ2 0x04
#define ICW3_SLAVE_IDENTITY 0x02

/* ICW4: 8086 mode, normal end of interrupt. */
#define ICW4_8086 0x01

#define MASK_ALL 0xFF

/* OCW2: non-specific end of interrupt. OCW3: the next read of the command port is the ISR. */
#define OCW2_END_OF_INTERRUPT 0x20
#define OCW3_READ_IN_SERVICE 0x0B
/* OCW3: the next read of the command port is the IRR, the lines requesting. */
#define OCW3_READ_REQUESTS 0x0A

/* The edge/level registers, a bit a line, set for level: lines 0 to 7, then 8 to 15. */
#define MASTER_TRIGGER 0x4D0
#define SLAVE_TRIGGER 0x4D1

#define LINES_PER_CONTROLLER 8U
#define SPURIOUS_LINE 7U

/*
 * An 8259 needs a moment between initialization words on real hardware; a
 * write to an unused port is the conventional delay.
 */
#define DELAY_PORT 0x80

static void write_slowly(uint16_t port, uint8_t value)
{
    ioport_outb(port, value);
    ioport_outb(DELAY_PORT, 0);
}

void pic_init(void)
{
    write_slowly(MASTER_COMMAND, ICW1_INIT_WITH_ICW4);
    write_slowly(SLAVE_COMMAND, ICW1_INIT_WITH_ICW4);
    write_slowly(MASTER_DATA, PIC_VECTOR_BASE);
    write_slowly(SLAVE_DATA, PIC_VECTOR_BASE + 8);
    write_slowly(MASTER_DATA, ICW3_MASTER_SLAVE_ON_IRQ2);
    write_slowly(SLAVE_DATA, ICW3_SLAVE_IDENTITY);
    write_slowly(MASTER_DATA, ICW4_8086);
    write_slowly(SLAVE_DATA, ICW4_8086);

    write_slowly(MASTER_DATA, MASK_ALL);
    write_slowly(SLAVE_DATA, MASK_ALL);
}

void pic_unmask(uint32_t line)
{
    uint16_t data = line < LINES_PER_CONTROLLER ? MASTER_DATA : SLAVE_DATA;
    uint8_t bit = (uint8_t) (1U << (line % LINES_PER_CONTROLLER));

    ioport_outb(data, (uint8_t) (ioport_inb(data) & ~bit));
}

void pic_mask(uint32_t line)
{
    uint16_t data = line < LINES_PER_CONTROLLER ? MASTER_DATA : SLAVE_DATA;
    uint8_t bit = (uint8_t) (1U << (line % LINES_PER_CONTROLLER));

    ioport_outb(data, (uint8_t) (ioport_inb(data) | bit));
}

uint16_t pic_open_lines(void)
{
    uint16_t masked = (uint16_t) (ioport_inb(MASTER_DATA) | (ioport_inb(SLAVE_DATA) << 8));

    return (uint16_t) ~masked;
}

void pic_set_level(uint32_t line, bool level)
{
    uint16_t port = line < LINES_PER_CONTROLLER ? MASTER_TRIGGER : SLAVE_TRIGGER;
    uint8_t bit = (uint8_t) (1U << (line % LINES_PER_CONTROLLER));
    uint32_t flags = cpu_interrupts_save();
    uint8_t others = (uint8_t) (ioport_inb(port) & ~bit);

    ioport_outb(port, (uint8_t) (level ? others | bit : others));
    cpu_interrupts_restore(flags);
}

uint16_t pic_level_lines(void)
{
    return (uint16_t) (ioport_inb(MASTER_TRIGGER) | (ioport_inb(SLAVE_TRIGGER) << 8));
}

void pic_end_of_interrupt(uint32_t line)
{
    if (line >= LINES_PER_CONTROLLER) {
        ioport_outb(SLAVE_COMMAND, OCW2_END_OF_INTERRUPT);
    }

    ioport_outb(MASTER_COMMAND, OCW2_END_OF_INTERRUPT);
}

static bool in_service(uint16_t command, uint32_t line)
{
    ioport_outb(command, OCW3_READ_IN_SERVICE);

    return (ioport_inb(command) & (1U << line)) != 0;
}

bool pic_master_requested(uint32_t line)
{
    ioport_outb(MASTER_COMMAND, OCW3_READ_REQUESTS);

    return line < LINES_PER_CONTROLLER && (ioport_inb(MASTER_COMMAND) & (1U << line)) != 0;
}

bool pic_spurious(uint32_t line)
{
    if (line == SPURIOUS_LINE) {
        return !in_service(MASTER_COMMAND, SPURIOUS_LINE);
    }

    if (line == LINES_PER_CONTROLLER + SPURIOUS_LINE && !in_service(SLAVE_COMMAND, SPURIOUS_LINE)) {
        /* The master did see the slave's request on its cascade line. */
        ioport_outb(MASTER_COMMAND, OCW2_END_OF_INTERRUPT);
        return true;
    }

    return false;
}
