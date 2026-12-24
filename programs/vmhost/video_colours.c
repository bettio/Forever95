/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * INT 10h's calls for colours, as the VGA's BIOS documents them (ADR-359).
 * D3VID read 1010h's on Windows 95; the rest are not measured. A table of
 * colours in the program's memory is three bytes each, red first.
 */
#include "video_colours.h"

#include <stddef.h>
#include <stdint.h>

/* 1002h's and 1009h's table: the sixteen colours, then the border's. */
#define TABLE_SIZE (VGA_ATTRIBUTE_COLOURS + 1U)
#define COLOUR_BITS 0x3FU
#define COLOUR_BYTES 3U
/* A colour's share of a grey, of 100: 30, 59 and 11 (IBM's). */
#define GREY_RED 30U
#define GREY_GREEN 59U
#define GREY_BLUE 11U
/* 1013h's pages: 16 of 16 colours, or four of 64, their number in the register's bits 2 and 3. */
#define PAGE_BITS 0x0FU
#define PAGE_OF_64_BITS 0x03U
#define PAGE_OF_64_SHIFT 2U

static uint8_t low_byte(uint32_t reg)
{
    return (uint8_t) (reg & 0xFFU);
}

static uint8_t high_byte(uint32_t reg)
{
    return (uint8_t) ((reg >> 8) & 0xFFU);
}

static void set_low(uint32_t *reg, uint8_t value)
{
    *reg = (*reg & ~0xFFU) | value;
}

static void set_high(uint32_t *reg, uint8_t value)
{
    *reg = (*reg & ~0xFF00U) | ((uint32_t) value << 8);
}

/* 1002h and 1009h, the table at ES:DX. */
static void all_registers(Vga *card, Vm *vm, const GuestRegs *regs, bool set)
{
    uint8_t table[TABLE_SIZE];

    if (!set) {
        for (uint32_t at = 0; at < VGA_ATTRIBUTE_COLOURS; at++) {
            table[at] = card->attribute[at];
        }
        table[VGA_ATTRIBUTE_COLOURS] = card->attribute[VGA_ATTRIBUTE_BORDER];
        (void) cpu_write(vm, regs->es, cpu_offset(vm, regs->edx), table, sizeof(table));
        return;
    }
    if (cpu_read(vm, regs->es, cpu_offset(vm, regs->edx), table, sizeof(table))) {
        for (uint32_t at = 0; at < VGA_ATTRIBUTE_COLOURS; at++) {
            card->attribute[at] = table[at] & COLOUR_BITS;
        }
        card->attribute[VGA_ATTRIBUTE_BORDER] = table[VGA_ATTRIBUTE_COLOURS];
    }
}

/* 1012h and 1017h: CX of the DAC's colours from BX on, the table at ES:DX. */
static void block(Vga *card, Vm *vm, const GuestRegs *regs, bool set)
{
    uint8_t first = low_byte(regs->ebx);
    uint16_t count = (uint16_t) (regs->ecx & 0xFFFFU);

    for (uint32_t i = 0; i < count && i < VGA_COLOURS; i++) {
        VgaColour *colour = &card->colours[(first + i) % VGA_COLOURS];
        uint32_t at = cpu_offset(vm, regs->edx + i * COLOUR_BYTES);
        uint8_t bytes[COLOUR_BYTES] = {colour->red, colour->green, colour->blue};

        if (!set) {
            (void) cpu_write(vm, regs->es, at, bytes, sizeof(bytes));
        } else if (cpu_read(vm, regs->es, at, bytes, sizeof(bytes))) {
            *colour = (VgaColour) {bytes[0] & COLOUR_BITS, bytes[1] & COLOUR_BITS,
                                   bytes[2] & COLOUR_BITS};
        }
    }
}

/* 101Bh: CX of the DAC's colours from BX on made greys as bright. */
static void to_greys(Vga *card, const GuestRegs *regs)
{
    uint8_t first = low_byte(regs->ebx);
    uint16_t count = (uint16_t) (regs->ecx & 0xFFFFU);

    for (uint32_t i = 0; i < count && i < VGA_COLOURS; i++) {
        VgaColour *colour = &card->colours[(first + i) % VGA_COLOURS];
        uint8_t grey = (uint8_t) ((colour->red * GREY_RED + colour->green * GREY_GREEN +
                                   colour->blue * GREY_BLUE + 50U) /
                                  100U);

        *colour = (VgaColour) {grey, grey, grey};
    }
}

/* 1013h: how the sixteen colours find theirs in the DAC, by four pages of 64 or 16 of 16. */
static bool set_pages(Vga *card, uint8_t what, uint8_t value)
{
    uint8_t *mode = &card->attribute[VGA_ATTRIBUTE_MODE];

    if (what == 0) {
        *mode = (uint8_t) ((*mode & ~VGA_MODE_PAGES_OF_16) |
                           ((value & 1U) != 0 ? VGA_MODE_PAGES_OF_16 : 0U));
        return true;
    }
    if (what == 1U) {
        card->attribute[VGA_ATTRIBUTE_PAGE] =
            (*mode & VGA_MODE_PAGES_OF_16) != 0
                ? value & PAGE_BITS
                : (uint8_t) ((value & PAGE_OF_64_BITS) << PAGE_OF_64_SHIFT);
        return true;
    }

    return false;
}

/* In the numbers that a CGA's modes give their colours: the bright ones, and what 0Bh tells apart. */
#define CGA_BRIGHT 0x10U
#define CGA_BACKGROUND 0x07U
#define CGA_BACKGROUND_BRIGHT 0x08U
#define CGA_COLOURS 3U

void video_colours_cga(Vga *card, uint8_t which, uint8_t value)
{
    uint8_t *colours = card->attribute;

    if (which == 0) {
        colours[0] = (uint8_t) ((value & CGA_BACKGROUND) |
                                ((value & CGA_BACKGROUND_BRIGHT) != 0 ? CGA_BRIGHT : 0U));
        colours[VGA_ATTRIBUTE_BORDER] = colours[0];
    }
    for (uint32_t colour = 1; colour <= CGA_COLOURS; colour++) {
        if (which == 0) {
            colours[colour] = (uint8_t) ((colours[colour] & ~CGA_BRIGHT) | (value & CGA_BRIGHT));
        } else {
            colours[colour] = (uint8_t) ((colours[colour] & ~1U) | (value & 1U));
        }
    }
}

bool video_colours_call(Vga *card, Vm *vm, GuestRegs *regs)
{
    uint8_t al = low_byte(regs->eax);
    uint8_t bl = low_byte(regs->ebx);
    uint8_t bh = high_byte(regs->ebx);
    uint8_t *mode = &card->attribute[VGA_ATTRIBUTE_MODE];
    VgaColour *colour = &card->colours[bl];

    switch (al) {
    case 0x00:
        if (bl < VGA_ATTRIBUTE_REGISTERS) {
            card->attribute[bl] = bl < VGA_ATTRIBUTE_COLOURS ? bh & COLOUR_BITS : bh;
        }
        return true;
    case 0x01:
        card->attribute[VGA_ATTRIBUTE_BORDER] = bh;
        return true;
    case 0x02:
    case 0x09:
        all_registers(card, vm, regs, al == 0x02);
        return true;
    case 0x03:
        *mode = (uint8_t) ((*mode & ~VGA_MODE_BLINK) | (bl != 0 ? VGA_MODE_BLINK : 0U));
        return true;
    case 0x07:
        set_high(&regs->ebx, bl < VGA_ATTRIBUTE_REGISTERS ? card->attribute[bl] : 0);
        return true;
    case 0x08:
        set_high(&regs->ebx, card->attribute[VGA_ATTRIBUTE_BORDER]);
        return true;
    case 0x10:
        *colour =
            (VgaColour) {high_byte(regs->edx) & COLOUR_BITS, high_byte(regs->ecx) & COLOUR_BITS,
                         low_byte(regs->ecx) & COLOUR_BITS};
        return true;
    case 0x12:
    case 0x17:
        block(card, vm, regs, al == 0x12);
        return true;
    case 0x13:
        return set_pages(card, bl, bh);
    case 0x15:
        set_high(&regs->edx, colour->red);
        set_high(&regs->ecx, colour->green);
        set_low(&regs->ecx, colour->blue);
        return true;
    case 0x18:
        card->colour_mask = bl;
        return true;
    case 0x19:
        set_low(&regs->ebx, card->colour_mask);
        return true;
    case 0x1A: {
        bool of_16 = (*mode & VGA_MODE_PAGES_OF_16) != 0;
        uint8_t page = card->attribute[VGA_ATTRIBUTE_PAGE];

        set_low(&regs->ebx, of_16 ? 1 : 0);
        set_high(&regs->ebx, of_16 ? page : page >> PAGE_OF_64_SHIFT);
        return true;
    }
    case 0x1B:
        to_greys(card, regs);
        return true;
    default:
        return false;
    }
}
