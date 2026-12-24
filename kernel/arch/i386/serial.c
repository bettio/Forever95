/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "serial.h"

#include <stdbool.h>

#include "ioport.h"
#include "kernel_log.h"
#include "libk.h"

#define COM1_BASE 0x3F8

#define COM1_DATA (COM1_BASE + 0)
#define COM1_INTERRUPT_ENABLE (COM1_BASE + 1)
#define COM1_DIVISOR_LOW (COM1_BASE + 0)
#define COM1_DIVISOR_HIGH (COM1_BASE + 1)
#define COM1_FIFO_CONTROL (COM1_BASE + 2)
#define COM1_LINE_CONTROL (COM1_BASE + 3)
#define COM1_MODEM_CONTROL (COM1_BASE + 4)
#define COM1_LINE_STATUS (COM1_BASE + 5)

#define LINE_CONTROL_8N1 0x03
#define LINE_CONTROL_DLAB 0x80

/* Enable the FIFOs, clear both of them, and trigger at 14 bytes. */
#define FIFO_CONTROL_ENABLE_AND_CLEAR 0xC7

#define MODEM_CONTROL_DTR_RTS 0x03

#define LINE_STATUS_TRANSMIT_EMPTY 0x20

/* 115200 baud: the 1.8432 MHz UART clock divided by a divisor of 1. */
#define BAUD_DIVISOR 1

/* Many PCs have no COM1. What is read where none is may never say that it is ready. */
static bool present;

void serial_init(void)
{
    ioport_outb(COM1_INTERRUPT_ENABLE, 0x00);

    ioport_outb(COM1_LINE_CONTROL, LINE_CONTROL_DLAB);
    ioport_outb(COM1_DIVISOR_LOW, BAUD_DIVISOR & 0xFF);
    ioport_outb(COM1_DIVISOR_HIGH, (BAUD_DIVISOR >> 8) & 0xFF);
    ioport_outb(COM1_LINE_CONTROL, LINE_CONTROL_8N1);
    present = ioport_inb(COM1_LINE_CONTROL) == LINE_CONTROL_8N1;

    ioport_outb(COM1_FIFO_CONTROL, FIFO_CONTROL_ENABLE_AND_CLEAR);
    ioport_outb(COM1_MODEM_CONTROL, MODEM_CONTROL_DTR_RTS);
}

void serial_putc_unlogged(char ch)
{
    if (!present) {
        return;
    }

    while ((ioport_inb(COM1_LINE_STATUS) & LINE_STATUS_TRANSMIT_EMPTY) == 0) {
        /* The UART has not drained the holding register yet. */
    }

    ioport_outb(COM1_DATA, (uint8_t) ch);
}

void serial_putc(char ch)
{
    kernel_log_put(kernel_log_machine(), (uint8_t) ch);
    serial_putc_unlogged(ch);
}

void serial_write_unlogged(const char *text)
{
    for (size_t i = 0; text[i] != '\0'; i++) {
        serial_putc_unlogged(text[i]);
    }
}

void serial_write(const char *text)
{
    for (size_t i = 0; text[i] != '\0'; i++) {
        serial_putc(text[i]);
    }
}

void serial_write_hex8(uint32_t value)
{
    char buf[LIBK_HEX8_SIZE];

    libk_u32_to_hex8(value, buf);
    serial_write(buf);
}

void serial_write_dec(uint32_t value)
{
    char buf[LIBK_DEC32_SIZE];

    libk_u32_to_dec(value, buf);
    serial_write(buf);
}

void serial_write_line(const char *text)
{
    serial_write(text);
    serial_putc('\n');
}
