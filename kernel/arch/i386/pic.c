/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "pic.h"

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

bool pic_is_masked(void)
{
    return ioport_inb(MASTER_DATA) == MASK_ALL && ioport_inb(SLAVE_DATA) == MASK_ALL;
}
