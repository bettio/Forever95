/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * What is said of an exception that ended a DOS program (ADR-357). Windows 95
 * has a sentence each for an invalid instruction, a general protection
 * exception and a page fault, and one for every other (run D3); so here, in
 * our own words, the last with the exception's number.
 */

#include "dosfault.h"

#define INVALID_OPCODE 6U
#define GENERAL_PROTECTION 13U
#define PAGE_FAULT 14U
#define INTERRUPT_LINES 16U
#define SHORT_OFFSET_LAST 0xFFFFU

/* Adds @p text at @p at, ended, and returns where its end is. */
static char *put(char *at, const char *text)
{
    while (*text != '\0') {
        *at++ = *text++;
    }
    *at = '\0';

    return at;
}

static char *put_hex(char *at, uint32_t value, uint32_t digits)
{
    for (uint32_t shift = 4U * digits; shift != 0; shift -= 4U) {
        *at++ = "0123456789ABCDEF"[(value >> (shift - 4U)) & 0xFU];
    }
    *at = '\0';

    return at;
}

static char *put_line_number(char *at, uint32_t line)
{
    char digits[3] = {(char) ('0' + line / 10U), (char) ('0' + line % 10U), '\0'};

    return put(at, line < 10U ? &digits[1] : digits);
}

static void put_words(uint32_t vector, char *out)
{
    switch (vector) {
    case INVALID_OPCODE:
        put(out, "It ran an instruction that the processor does not know.");
        break;
    case GENERAL_PROTECTION:
        put(out, "It did something that the processor does not allow.");
        break;
    case PAGE_FAULT:
        put(out, "It used memory that is not there.");
        break;
    default:
        put(put_hex(put(out, "The processor stopped it with exception "), vector, 2), "h.");
        break;
    }
}

/* Windows 95 wrote four digits for 32-bit code too, at offsets that fit them. */
static void put_place(const GuestRegs *regs, char *out)
{
    put_hex(put(put_hex(out, regs->cs, 4), ":"), regs->eip, regs->eip > SHORT_OFFSET_LAST ? 8 : 4);
}

/* PROVISIONAL: Windows 95 was only seen to write "None". */
static void put_served(uint16_t served, char *out)
{
    const char *before = "IRQ ";

    put(out, "None");
    for (uint32_t line = 0; line < INTERRUPT_LINES; line++) {
        if (((served >> line) & 1U) != 0) {
            out = put_line_number(put(out, before), line);
            before = ", ";
        }
    }
}

void dosfault_texts(uint32_t vector, const GuestRegs *regs, uint16_t served,
                    DosFaultTexts *texts_out)
{
    put_words(vector, texts_out->words);
    put_place(regs, texts_out->place);
    put_served(served, texts_out->served);

    char *at = put(texts_out->line, "USER_EXCEPTION: DOS vector=");

    put(put(put(put_hex(at, vector, 2), " at="), texts_out->place), "\r\n");
}
