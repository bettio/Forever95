/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The BIOS's letters in the graphics modes (ADR-366): each way a mode keeps
 * its pixels, asked for through INT 10h alone, with a table of the test's own
 * in the ROM's place.
 */
#include <string.h>

#include "bios.h"
#include "host_test.h"
#include "vga_memory.h"
#include "video.h"
#include "video_glyphs.h"
#include "vmhost_fake.h"

#define ROM 0xC0000U
/* A table of a program's own. */
#define OWN_SEGMENT 0x3000U
#define OWN 0x30000U
#define VESA_DONE 0x004FU

static VmhostFake glyphs_fake;
static Vm glyphs_vm;
static Video glyphs_video;
static uint8_t glyphs_memory[VGA_CARD_MEMORY];

static uint32_t glyphs_counts(void *context)
{
    (void) context;

    return 0;
}

static uint8_t *glyphs_ram(void *context, uint32_t size)
{
    (void) context;
    (void) size;

    return glyphs_memory;
}

/* The fake's memory is no mapping: what a mode shows at A000h is looked at by INT 10h alone. */
static bool glyphs_window(void *context, uint32_t offset)
{
    (void) context;
    (void) offset;

    return true;
}

static const VideoHost glyphs_host = {glyphs_counts, glyphs_ram, glyphs_window, NULL, NULL};

/* A letter's line as the test's tables have it, unlike in every letter, line and size. */
static uint8_t glyphs_line(uint32_t c, uint32_t height, uint32_t line)
{
    return c == 0 ? 0 : (uint8_t) (c ^ (line * 37U + height));
}

static void glyphs_lay(uint32_t at, uint32_t height)
{
    for (uint32_t c = 0; c < 256U; c++) {
        for (uint32_t line = 0; line < height; line++) {
            glyphs_fake.memory[at + c * height + line] = glyphs_line(c, height, line);
        }
    }
}

static GuestRegs glyphs_int(uint16_t ax, uint16_t bx, uint16_t cx, uint16_t dx)
{
    GuestRegs regs;

    memset(&regs, 0, sizeof(regs));
    regs.eax = ax;
    regs.ebx = bx;
    regs.ecx = cx;
    regs.edx = dx;
    regs.es = OWN_SEGMENT;
    host_expect("a video service", video_call(&glyphs_video, &glyphs_vm, &regs));

    return regs;
}

static void glyphs_start(uint16_t mode)
{
    memset(glyphs_memory, 0, sizeof(glyphs_memory));
    vmhost_fake_start(&glyphs_vm, &glyphs_fake, NULL, 0);
    host_expect("the BIOS laid", bios_start(&glyphs_vm));
    glyphs_lay(ROM + GLYPHS_ROM_8, 8);
    glyphs_lay(ROM + GLYPHS_ROM_14, 14);
    glyphs_lay(ROM + GLYPHS_ROM_16, 16);
    host_expect("the screen started", video_start(&glyphs_video, &glyphs_vm, &glyphs_host, NULL));
    if (mode >= 0x100U) {
        host_expect_u32("a mode of VESA's", glyphs_int(0x4F02, mode, 0, 0).eax, VESA_DONE);
    } else {
        (void) glyphs_int(mode, 0, 0, 0);
    }
}

static uint32_t glyphs_pixel(uint32_t x, uint32_t y)
{
    return glyphs_int(0x0D00, 0, (uint16_t) x, (uint16_t) y).eax & 0xFFU;
}

/* How many pixels of the letter's cell are not @p colour where @p c has a dot, and @p back
 * elsewhere. */
static uint32_t glyphs_unlike(uint32_t row, uint32_t column, uint32_t c, uint32_t height,
                              uint32_t colour, uint32_t back)
{
    uint32_t unlike = 0;

    for (uint32_t line = 0; line < height; line++) {
        for (uint32_t dot = 0; dot < 8U; dot++) {
            bool inked = (glyphs_line(c, height, line) & (0x80U >> dot)) != 0;

            if (glyphs_pixel(column * 8U + dot, row * height + line) != (inked ? colour : back)) {
                unlike++;
            }
        }
    }

    return unlike;
}

typedef struct
{
    const char *name;
    uint16_t mode;
    uint16_t columns;
    uint16_t rows;
    uint16_t height;
    /* The most a pixel holds, and whether bit 7 of a colour turns it. */
    uint8_t most;
    bool turns;
} GlyphsMode;

static const GlyphsMode glyphs_modes[] = {
    {"320x200 in 4", 0x04, 40, 25, 8, 3, true},
    {"640x200 in 2", 0x06, 80, 25, 8, 1, true},
    {"320x200 in 16", 0x0D, 40, 25, 8, 15, true},
    {"640x200 in 16", 0x0E, 80, 25, 8, 15, true},
    {"640x350 in 16", 0x10, 80, 25, 14, 15, true},
    {"640x480 in 16", 0x12, 80, 30, 16, 15, true},
    {"320x200 in 256", 0x13, 40, 25, 8, 255, false},
    {"800x600 in 256", 0x103, 100, 37, 16, 255, false},
};

static void letters_in(const GlyphsMode *mode)
{
    uint16_t last = (uint16_t) (((mode->rows - 1U) << 8) | (mode->columns - 1U));
    uint8_t colour = mode->most == 255 ? 0x8E : mode->most == 15 ? 13 : 1;
    uint16_t place = 0x0205;

    glyphs_start(mode->mode);
    host_expect_u32(mode->name, glyphs_int(0x1130, 0x0100, 0, 0).ecx, mode->height);
    host_expect_u32("the last row", glyphs_int(0x1130, 0x0100, 0, 0).edx, mode->rows - 1U);

    /* 09h: three of them, the cursor where it was; 08h finds the letter. */
    (void) glyphs_int(0x0200, 0, 0, place);
    (void) glyphs_int(0x0941, colour, 3, 0);
    host_expect_u32("the third", glyphs_unlike(2, 7, 'A', mode->height, colour, 0), 0);
    host_expect_u32("no fourth", glyphs_unlike(2, 8, 0, mode->height, 0, 0), 0);
    host_expect_u32("the cursor stays", glyphs_int(0x0300, 0, 0, 0).edx, place);
    host_expect_u32("read", glyphs_int(0x0800, 0, 0, 0).eax & 0xFFU, 'A');

    /* Over it, by 0Ah: dots of the other letter alone, then turned by one it has. */
    (void) glyphs_int(0x0A62, colour, 1, 0);
    host_expect_u32("another instead", glyphs_unlike(2, 5, 'b', mode->height, colour, 0), 0);
    (void) glyphs_int(0x0962, (uint16_t) (0x80U | colour), 1, 0);
    if (mode->turns) {
        host_expect_u32("turned away", glyphs_unlike(2, 5, 0, mode->height, 0, 0), 0);
        host_expect_u32("read as the blank one", glyphs_int(0x0800, 0, 0, 0).eax & 0xFFU, 0);
    } else {
        host_expect_u32("the whole byte a colour",
                        glyphs_unlike(2, 5, 'b', mode->height, 0x80U | colour, 0), 0);
    }

    /* 0Eh at the last place: the screen goes up a row, its new one empty. */
    (void) glyphs_int(0x0200, 0, 0, last);
    (void) glyphs_int(0x0E5A, 1, 0, 0);
    host_expect_u32("a row up", glyphs_unlike(1, 7, 'A', mode->height, colour, 0), 0);
    host_expect_u32("the last letter too",
                    glyphs_unlike(mode->rows - 2U, mode->columns - 1U, 'Z', mode->height, 1, 0), 0);
    host_expect_u32("an empty row",
                    glyphs_unlike(mode->rows - 1U, mode->columns - 1U, 0, mode->height, 0, 0), 0);
    host_expect_u32("the cursor at its start", glyphs_int(0x0300, 0, 0, 0).edx,
                    (mode->rows - 1U) << 8);

    /* 07h: columns 6 to 7 of rows 1 to 3 down by one, colour 1 above them. */
    (void) glyphs_int(0x0701, 0x0100, 0x0106, 0x0307);
    host_expect_u32("a row down", glyphs_unlike(2, 7, 'A', mode->height, colour, 0), 0);
    host_expect_u32("the first filled", glyphs_unlike(1, 7, 0, mode->height, 0, 1), 0);
    host_expect_u32("what is left of it as it was",
                    glyphs_unlike(1, 5, mode->turns ? 0 : 'b', mode->height, 0x80U | colour, 0), 0);

    /* 06h of no rows: the area emptied, to its last letter and no further. */
    (void) glyphs_int(0x0600, 0, 0x0206, 0x0207);
    host_expect_u32("emptied", glyphs_unlike(2, 7, 0, mode->height, 0, 0), 0);
    host_expect_u32("not the row above", glyphs_unlike(1, 7, 0, mode->height, 0, 1), 0);
}

/* A program's own letters: INT 43h's, and INT 1Fh's for a CGA's second half. */
static void letters_pointed(void)
{
    static const uint8_t own[] = {0x81, 0x42, 0x24, 0x18, 0x18, 0x24, 0x42, 0x81};
    GuestRegs regs;

    glyphs_start(0x04);
    memcpy(&glyphs_fake.memory[OWN + 0x100U + 3U * 8U], own, sizeof(own));
    memset(&regs, 0, sizeof(regs));
    regs.eax = 0x1120;
    regs.es = OWN_SEGMENT;
    regs.ebp = 0x0100;
    host_expect("a CGA's second half", video_call(&glyphs_video, &glyphs_vm, &regs));
    (void) glyphs_int(0x0983, 2, 1, 0);
    host_expect_u32("its fourth letter's first dot", glyphs_pixel(0, 0), 2);
    host_expect_u32("and no other beside it", glyphs_pixel(1, 0), 0);
    host_expect_u32("its middle", glyphs_pixel(3, 3), 2);
    regs = glyphs_int(0x1130, 0x0000, 0, 0);
    host_expect_u32("where it is, the segment", regs.es, OWN_SEGMENT);
    host_expect_u32("and the offset", regs.ebp, 0x0100);
    (void) glyphs_int(0x0941, 2, 1, 0);
    host_expect_u32("the first half the ROM's", glyphs_unlike(0, 0, 'A', 8, 2, 0), 0);

    glyphs_start(0x12);
    glyphs_lay(OWN, 10);
    memset(&regs, 0, sizeof(regs));
    regs.eax = 0x1121;
    regs.ebx = 0x0003;
    regs.ecx = 10;
    regs.es = OWN_SEGMENT;
    host_expect("letters of ten lines", video_call(&glyphs_video, &glyphs_vm, &regs));
    regs = glyphs_int(0x1130, 0x0100, 0, 0);
    host_expect_u32("ten", regs.ecx, 10);
    host_expect_u32("43 rows of them", regs.edx, 42);
    host_expect_u32("the table's place", regs.es, OWN_SEGMENT);
    (void) glyphs_int(0x0200, 0, 0, 0x2A00);
    (void) glyphs_int(0x09F1, 9, 1, 0);
    host_expect_u32("one on the last row", glyphs_unlike(42, 0, 0xF1, 10, 9, 0), 0);
    (void) glyphs_int(0x1122, 0, 0, 34);
    host_expect_u32("the ROM's again, of 14 lines", glyphs_int(0x1130, 0x0100, 0, 0).ebp,
                    GLYPHS_ROM_14);
    host_expect_u32("DL rows", glyphs_int(0x1130, 0, 0, 0).edx, 33);
}

/* The tables 30h tells of, and a page of its own. */
static void letters_told(void)
{
    static const uint16_t tables[] = {GLYPHS_ROM_8_CGA, GLYPHS_ROM_16,    GLYPHS_ROM_14,
                                      GLYPHS_ROM_8,     GLYPHS_ROM_8_CGA, GLYPHS_ROM_NINE,
                                      GLYPHS_ROM_16,    GLYPHS_ROM_NINE};

    glyphs_start(0x03);
    for (uint16_t which = 0; which < sizeof(tables) / sizeof(tables[0]); which++) {
        GuestRegs regs = glyphs_int(0x1130, (uint16_t) (which << 8), 0, 0);

        host_expect_u32("the ROM", regs.es, GLYPHS_ROM_SEGMENT);
        host_expect_u32("a table's place", regs.ebp, tables[which]);
    }
    /* Text's own letters stay cells. */
    (void) glyphs_int(0x0941, 0x1E, 1, 0);
    host_expect_u32("a cell", glyphs_fake.memory[0xB8000U], 'A');
    host_expect_u32("its colours", glyphs_fake.memory[0xB8001U], 0x1E);

    /* The second page of 0Dh: its letters are not the first's. */
    glyphs_start(0x0D);
    (void) glyphs_int(0x0941, 0x0104, 1, 0);
    host_expect_u32("nothing on the first page", glyphs_unlike(0, 0, 0, 8, 0, 0), 0);
    host_expect_u32("a line of it on the second", glyphs_memory[2U * VGA_PLANE_SIZE + 0x2000U],
                    glyphs_line('A', 8, 0));
    host_expect_u32("in its plane alone", glyphs_memory[0x2000U], 0);
}

/* 13h: a string with its colours in it, BEL to CR obeyed, and one without. */
static void letters_in_strings(void)
{
    static const uint8_t with[] = {'A', 1, '\r', 1, '\n', 1, 'B', 2};
    GuestRegs regs;

    glyphs_start(0x12);
    memcpy(&glyphs_fake.memory[OWN], with, sizeof(with));
    memset(&regs, 0, sizeof(regs));
    regs.eax = 0x1303;
    regs.ecx = 4;
    regs.edx = 0x0304;
    regs.es = OWN_SEGMENT;
    host_expect("a string", video_call(&glyphs_video, &glyphs_vm, &regs));
    host_expect_u32("its first letter", glyphs_unlike(3, 4, 'A', 16, 1, 0), 0);
    host_expect_u32("the next line's", glyphs_unlike(4, 0, 'B', 16, 2, 0), 0);
    host_expect_u32("the cursor after it", glyphs_int(0x0300, 0, 0, 0).edx, 0x0401);
}

void test_vmhost_glyphs(void)
{
    for (size_t at = 0; at < sizeof(glyphs_modes) / sizeof(glyphs_modes[0]); at++) {
        letters_in(&glyphs_modes[at]);
    }
    letters_pointed();
    letters_told();
    letters_in_strings();
}
