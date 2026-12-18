/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "f95_info.h"

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

/* The fields of the Multiboot information block this loader fills, by offset. */
#define INFO_FLAGS 0
#define INFO_COMMAND_LINE 16
#define INFO_MODULES_COUNT 20
#define INFO_MODULES_ADDRESS 24
#define INFO_MEMORY_MAP_LENGTH 44
#define INFO_MEMORY_MAP_ADDRESS 48
#define INFO_LOADER_NAME 64
#define INFO_FRAMEBUFFER_ADDRESS 88
#define INFO_FRAMEBUFFER_PITCH 96
#define INFO_FRAMEBUFFER_WIDTH 100
#define INFO_FRAMEBUFFER_HEIGHT 104
#define INFO_FRAMEBUFFER_DEPTH 108
#define INFO_FRAMEBUFFER_TYPE 109
/*
 * GRUB's own structure puts the colour fields in a union with the 32-bit
 * palette address, so they start at 112, not at 110 where the Multiboot text
 * puts them; the kernel reads them where GRUB writes them.
 */
#define INFO_FRAMEBUFFER_COLOURS 112
#define FRAMEBUFFER_TYPE_RGB 1

#define MODULE_START 0
#define MODULE_END 4
#define MODULE_LINE 8

#define REGION_SIZE_FIELD 0
#define REGION_BASE 4
#define REGION_LENGTH 12
#define REGION_TYPE 20
/* What an entry's size field counts: the 20 bytes after it. */
#define REGION_BIOS_SIZE 20

static void write_u32(uint8_t *at, uint32_t value)
{
    at[0] = (uint8_t) value;
    at[1] = (uint8_t) (value >> 8);
    at[2] = (uint8_t) (value >> 16);
    at[3] = (uint8_t) (value >> 24);
}

void f95_info_block(uint8_t block[F95_INFO_SIZE], const F95InfoParts *parts)
{
    uint32_t flags = F95_INFO_FLAG_COMMAND_LINE | F95_INFO_FLAG_MODULES;

    for (uint32_t i = 0; i < F95_INFO_SIZE; i++) {
        block[i] = 0;
    }

    write_u32(block + INFO_COMMAND_LINE, parts->command_line);
    write_u32(block + INFO_MODULES_COUNT, parts->modules_len);
    write_u32(block + INFO_MODULES_ADDRESS, parts->modules_len != 0 ? parts->modules : 0);
    if (parts->memory_map_size != 0) {
        flags |= F95_INFO_FLAG_MEMORY_MAP;
        write_u32(block + INFO_MEMORY_MAP_LENGTH, parts->memory_map_size);
        write_u32(block + INFO_MEMORY_MAP_ADDRESS, parts->memory_map);
    }
    if (parts->loader_name != 0) {
        flags |= F95_INFO_FLAG_LOADER_NAME;
        write_u32(block + INFO_LOADER_NAME, parts->loader_name);
    }
    if (parts->framebuffer != NULL) {
        const F95Framebuffer *framebuffer = parts->framebuffer;
        uint8_t *colours = block + INFO_FRAMEBUFFER_COLOURS;

        flags |= F95_INFO_FLAG_FRAMEBUFFER;
        write_u32(block + INFO_FRAMEBUFFER_ADDRESS, framebuffer->address);
        write_u32(block + INFO_FRAMEBUFFER_PITCH, framebuffer->pitch);
        write_u32(block + INFO_FRAMEBUFFER_WIDTH, framebuffer->width);
        write_u32(block + INFO_FRAMEBUFFER_HEIGHT, framebuffer->height);
        block[INFO_FRAMEBUFFER_DEPTH] = framebuffer->depth;
        block[INFO_FRAMEBUFFER_TYPE] = FRAMEBUFFER_TYPE_RGB;
        colours[0] = framebuffer->red_shift;
        colours[1] = framebuffer->red_bits;
        colours[2] = framebuffer->green_shift;
        colours[3] = framebuffer->green_bits;
        colours[4] = framebuffer->blue_shift;
        colours[5] = framebuffer->blue_bits;
    }
    write_u32(block + INFO_FLAGS, flags);
}

void f95_info_module(uint8_t record[F95_INFO_MODULE_SIZE], uint32_t start, uint32_t end,
                     uint32_t line)
{
    write_u32(record + MODULE_START, start);
    write_u32(record + MODULE_END, end);
    write_u32(record + MODULE_LINE, line);
    write_u32(record + MODULE_LINE + 4, 0);
}

void f95_info_region(uint8_t entry[F95_INFO_REGION_SIZE], const F95Region *region)
{
    write_u32(entry + REGION_SIZE_FIELD, REGION_BIOS_SIZE);
    write_u32(entry + REGION_BASE, region->base_low);
    write_u32(entry + REGION_BASE + 4, region->base_high);
    write_u32(entry + REGION_LENGTH, region->length_low);
    write_u32(entry + REGION_LENGTH + 4, region->length_high);
    write_u32(entry + REGION_TYPE, region->type);
}
