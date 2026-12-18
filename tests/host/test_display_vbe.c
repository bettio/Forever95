/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The display driver's VBE blocks (ADR-403): the information block read only
 * when it says VESA; a mode's block, VBE 3.0's linear pitch and fields taken
 * where given; and the mode chosen for a 640x480 desktop, the deepest direct
 * one with a linear framebuffer, as QEMU's two cards list theirs.
 */

#include "host_test.h"

#include <string.h>

#include "vbe.h"

static void put_u16(uint8_t *block, uint32_t at, uint16_t value)
{
    block[at] = (uint8_t) value;
    block[at + 1] = (uint8_t) (value >> 8);
}

static void put_u32(uint8_t *block, uint32_t at, uint32_t value)
{
    put_u16(block, at, (uint16_t) value);
    put_u16(block, at + 2, (uint16_t) (value >> 16));
}

typedef struct
{
    uint16_t number;
    uint16_t attributes;
    uint16_t width;
    uint16_t height;
    uint8_t bits;
    uint8_t model;
    uint16_t pitch;
    uint32_t base;
    uint8_t fields[6];
} TestMode;

static VbeMode parse(const TestMode *mode, uint16_t version)
{
    uint8_t block[VBE_MODE_BLOCK_SIZE];
    VbeMode out;

    memset(block, 0, sizeof(block));
    put_u16(block, 0x00, mode->attributes);
    put_u16(block, 0x10, mode->pitch);
    put_u16(block, 0x12, mode->width);
    put_u16(block, 0x14, mode->height);
    block[0x19] = mode->bits;
    block[0x1B] = mode->model;
    memcpy(block + 0x1F, mode->fields, sizeof(mode->fields));
    put_u32(block, 0x28, mode->base);
    vbe_mode_parse(block, version, mode->number, &out);

    return out;
}

static void test_display_vbe_info(void)
{
    uint8_t block[VBE_INFO_BLOCK_SIZE];
    VbeInfo info;

    memset(block, 0, sizeof(block));
    host_expect("no VESA, no block", !vbe_info_parse(block, &info));
    memcpy(block, "VESA", 4);
    put_u16(block, 0x04, 0x0300);
    put_u32(block, 0x0E, 0xC0001234);
    put_u16(block, 0x12, 256);
    host_expect("VESA's block read", vbe_info_parse(block, &info) && info.version == 0x0300 &&
                                         info.modes == 0xC0001234 && info.memory_kib == 16384);
}

static void test_display_vbe_mode(void)
{
    static const TestMode deep = {
        0x142, 0xBB, 640, 480, 32, 6, 2560, 0xFD000000, {8, 16, 8, 8, 8, 0}};
    VbeMode mode = parse(&deep, 0x0300);

    host_expect("a mode's block read",
                mode.number == 0x142 && mode.attributes == 0xBB && mode.width == 640 &&
                    mode.height == 480 && mode.bits_per_pixel == 32 && mode.memory_model == 6 &&
                    mode.pitch == 2560 && mode.base == 0xFD000000 && mode.red.size == 8 &&
                    mode.red.position == 16 && mode.green.position == 8 && mode.blue.position == 0);

    uint8_t block[VBE_MODE_BLOCK_SIZE];

    memset(block, 0, sizeof(block));
    put_u16(block, 0x10, 1280);
    put_u16(block, 0x32, 2560);
    block[0x1F] = 5;
    block[0x36] = 8;
    block[0x37] = 16;
    vbe_mode_parse(block, 0x0300, 1, &mode);
    host_expect("VBE 3.0's linear pitch and fields",
                mode.pitch == 2560 && mode.red.size == 8 && mode.red.position == 16);
    vbe_mode_parse(block, 0x0200, 1, &mode);
    host_expect("not before 3.0", mode.pitch == 1280 && mode.red.size == 5);
}

static void test_display_vbe_choose(void)
{
    static const TestMode std[] = {
        {0x101, 0xBB, 640, 480, 8, 4, 640, 0xFD000000, {0, 0, 0, 0, 0, 0}},
        {0x110, 0xBB, 640, 480, 15, 6, 1280, 0xFD000000, {5, 10, 5, 5, 5, 0}},
        {0x111, 0xBB, 640, 480, 16, 6, 1280, 0xFD000000, {5, 11, 6, 5, 5, 0}},
        {0x112, 0xBB, 640, 480, 24, 6, 1920, 0xFD000000, {8, 16, 8, 8, 8, 0}},
        {0x142, 0xBB, 640, 480, 32, 6, 2560, 0xFD000000, {8, 16, 8, 8, 8, 0}},
        {0x143, 0xBB, 800, 600, 32, 6, 3200, 0xFD000000, {8, 16, 8, 8, 8, 0}},
        {0x012, 0x3B, 640, 480, 4, 3, 80, 0, {0, 0, 0, 0, 0, 0}},
    };
    VbeMode modes[sizeof(std) / sizeof(std[0])];
    uint32_t count = sizeof(std) / sizeof(std[0]);

    for (uint32_t i = 0; i < count; i++) {
        modes[i] = parse(&std[i], 0x0300);
    }

    const VbeMode *chosen = vbe_choose(modes, count, 640, 480);

    host_expect("the standard card's 32 bits", chosen != NULL && chosen->number == 0x142);

    modes[4].attributes = 0x3B;
    chosen = vbe_choose(modes, count, 640, 480);
    host_expect("no linear framebuffer, the next deepest",
                chosen != NULL && chosen->number == 0x112);

    modes[3].memory_model = 4;
    chosen = vbe_choose(modes, count, 640, 480);
    host_expect("direct colour only", chosen != NULL && chosen->number == 0x111);

    modes[2].red.size = 9;
    modes[1].attributes &= (uint16_t) ~0x01;
    host_expect("none of the size", vbe_choose(modes, count, 640, 480) == NULL);
    host_expect("nor another size", vbe_choose(modes, count, 1024, 768) == NULL);
}

/*
 * The True Color sizes a card offers (ADR-404): each size once whose deepest
 * mode is 24 or 32 bits, at least 640x480, its framebuffer within the card's
 * memory, smallest first, whatever order the card lists them in.
 */
static void test_display_vbe_sizes(void)
{
    static const TestMode card[] = {
        {0x144, 0xBB, 1024, 768, 32, 6, 4096, 0xFD000000, {8, 16, 8, 8, 8, 0}},
        {0x143, 0xBB, 800, 600, 32, 6, 3200, 0xFD000000, {8, 16, 8, 8, 8, 0}},
        {0x113, 0xBB, 800, 600, 16, 6, 1600, 0xFD000000, {5, 11, 6, 5, 5, 0}},
        {0x142, 0xBB, 640, 480, 32, 6, 2560, 0xFD000000, {8, 16, 8, 8, 8, 0}},
        {0x116, 0xBB, 1152, 864, 16, 6, 2304, 0xFD000000, {5, 11, 6, 5, 5, 0}},
        {0x118, 0xBB, 1280, 1024, 24, 6, 3840, 0xFD000000, {8, 16, 8, 8, 8, 0}},
        {0x14C, 0xBB, 320, 200, 32, 6, 1280, 0xFD000000, {8, 16, 8, 8, 8, 0}},
        {0x200, 0xBB, 1600, 1200, 32, 6, 6400, 0xFD000000, {8, 16, 8, 8, 8, 0}},
    };
    VbeMode modes[sizeof(card) / sizeof(card[0])];
    uint32_t count = sizeof(card) / sizeof(card[0]);
    VbeSize sizes[8];

    for (uint32_t i = 0; i < count; i++) {
        modes[i] = parse(&card[i], 0x0300);
    }

    /* 4 MiB: 1600x1200x32's 7.5 MiB does not fit. */
    uint32_t found = vbe_true_color_sizes(modes, count, 4U * 1024U * 1024U, sizes, 8);

    host_expect("four sizes", found == 4);
    host_expect("smallest first", found == 4 && sizes[0].width == 640 && sizes[1].width == 800 &&
                                      sizes[2].width == 1024 && sizes[3].width == 1280 &&
                                      sizes[3].height == 1024);
    host_expect("no more than asked for",
                vbe_true_color_sizes(modes, count, 4U * 1024U * 1024U, sizes, 2) == 2);
    host_expect("16 MiB takes 1600x1200 too",
                vbe_true_color_sizes(modes, count, 16U * 1024U * 1024U, sizes, 8) == 5 &&
                    sizes[4].width == 1600);
}

void test_display_vbe(void)
{
    test_display_vbe_info();
    test_display_vbe_mode();
    test_display_vbe_choose();
    test_display_vbe_sizes();
}
