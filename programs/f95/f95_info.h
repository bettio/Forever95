/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The Multiboot information block F95 hands the kernel, as GRUB writes it:
 * the command line, the modules, the BIOS memory map, F95's name and the
 * framebuffer. The kernel reads only these (kernel/boot/multiboot1.c). Every
 * field is written byte by byte at its offset, so the block's bytes are the
 * same whatever compiler builds F95.
 */

#ifndef _F95_INFO_H_
#define _F95_INFO_H_

#include <stdbool.h>
#include <stdint.h>

#include "f95_layout.h"

/* The block through the framebuffer's colour fields, as the kernel reads it. */
#define F95_INFO_SIZE 120
#define F95_INFO_MODULE_SIZE 16
/* A memory map entry: its own size, then the BIOS's 20 bytes. */
#define F95_INFO_REGION_SIZE 24

#define F95_INFO_FLAG_COMMAND_LINE (1U << 2)
#define F95_INFO_FLAG_MODULES (1U << 3)
#define F95_INFO_FLAG_MEMORY_MAP (1U << 6)
#define F95_INFO_FLAG_LOADER_NAME (1U << 9)
#define F95_INFO_FLAG_FRAMEBUFFER (1U << 12)

/* A linear framebuffer as VBE describes it: the Multiboot type for direct RGB. */
typedef struct F95Framebuffer
{
    uint32_t address;
    uint32_t pitch;
    uint32_t width;
    uint32_t height;
    uint8_t depth;
    uint8_t red_shift;
    uint8_t red_bits;
    uint8_t green_shift;
    uint8_t green_bits;
    uint8_t blue_shift;
    uint8_t blue_bits;
} F95Framebuffer;

/* What the block points at, by physical address; 0 for what is not given. */
typedef struct F95InfoParts
{
    uint32_t command_line;
    uint32_t modules;
    uint32_t modules_len;
    uint32_t memory_map;
    uint32_t memory_map_size;
    uint32_t loader_name;
    const F95Framebuffer *framebuffer;
} F95InfoParts;

/**
 * @brief Write the information block
 *
 * A flag is set only for what is given, and every field not written is
 * zero.
 */
void f95_info_block(uint8_t block[F95_INFO_SIZE], const F95InfoParts *parts);

/**
 * @brief Write one module's record: its first byte, the byte after its
 *        last, and its line's address
 */
void f95_info_module(uint8_t record[F95_INFO_MODULE_SIZE], uint32_t start, uint32_t end,
                     uint32_t line);

/**
 * @brief Write one memory map entry
 */
void f95_info_region(uint8_t entry[F95_INFO_REGION_SIZE], const F95Region *region);

#endif
