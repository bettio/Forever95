/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#include "format.h"
#include "libk.h"

static uint32_t read_u32(const uint8_t *image, uint32_t offset)
{
    uint32_t value;
    memcpy(&value, image + offset, sizeof(value));

    return value;
}

static uint16_t read_u16(const uint8_t *image, uint32_t offset)
{
    uint16_t value;
    memcpy(&value, image + offset, sizeof(value));

    return value;
}

/*
 * One walk serves both passes, so what is applied is exactly what was checked.
 * The checking pass runs first over the whole table, which is what lets a
 * refusal leave the image untouched.
 *
 * A target inside the table itself is refused: patching it would change the
 * entries still to be read, and the second pass would then apply something
 * the first never saw.
 */
static pe_error_t walk_relocations(const PeHeaders *headers, uint8_t *image, uint32_t image_size,
                                   uint32_t delta, bool apply)
{
    IMAGE_DATA_DIRECTORY table = headers->data_directory[IMAGE_DIRECTORY_ENTRY_BASERELOC];
    uint64_t table_end = (uint64_t) table.VirtualAddress + table.Size;

    if (table_end > image_size) {
        return PeBadRelocBlock;
    }

    uint32_t offset = 0;

    while (offset < table.Size) {
        if (table.Size - offset < PE_BASE_RELOCATION_SIZE) {
            return PeBadRelocBlock;
        }

        uint32_t block = table.VirtualAddress + offset;
        uint32_t page = read_u32(image, block + PE_BASE_RELOCATION_VIRTUAL_ADDRESS_OFFSET);
        uint32_t block_size = read_u32(image, block + PE_BASE_RELOCATION_SIZE_OF_BLOCK_OFFSET);

        /* A block of size zero would never advance the walk. */
        if (block_size < PE_BASE_RELOCATION_SIZE ||
            (block_size % PE_BASE_RELOCATION_ENTRY_SIZE) != 0 || block_size > table.Size - offset) {
            return PeBadRelocBlock;
        }

        for (uint32_t entry = PE_BASE_RELOCATION_SIZE; entry < block_size;
             entry += PE_BASE_RELOCATION_ENTRY_SIZE) {
            uint16_t value = read_u16(image, block + entry);
            uint16_t type = (uint16_t) (value >> 12);
            uint64_t target = (uint64_t) page + (value & 0x0FFFU);

            /* Padding that keeps the next block four byte aligned. */
            if (type == IMAGE_REL_BASED_ABSOLUTE) {
                continue;
            }

            if (type != IMAGE_REL_BASED_HIGHLOW) {
                return PeUnsupportedRelocType;
            }

            if (target + sizeof(uint32_t) > image_size) {
                return PeRelocOutsideImage;
            }

            if (target + sizeof(uint32_t) > table.VirtualAddress && target < table_end) {
                return PeBadRelocBlock;
            }

            if (apply) {
                /* Unsigned wraparound makes a move downwards come out right. */
                uint32_t address = read_u32(image, (uint32_t) target) + delta;
                memcpy(image + target, &address, sizeof(address));
            }
        }

        offset += block_size;
    }

    return PeOk;
}

bool pe_is_relocatable(const PeHeaders *headers)
{
    return (headers->characteristics & IMAGE_FILE_RELOCS_STRIPPED) == 0 &&
           headers->data_directory[IMAGE_DIRECTORY_ENTRY_BASERELOC].Size != 0;
}

pe_error_t pe_relocate_image(const PeHeaders *headers, void *image, uint32_t image_size,
                             uint32_t load_base)
{
    uint32_t delta = load_base - headers->image_base;

    /* pe-loader-spec.md section 7: at the preferred base there is nothing to do. */
    if (delta == 0) {
        return PeOk;
    }

    pe_error_t error = walk_relocations(headers, image, image_size, delta, false);
    if (error != PeOk) {
        return error;
    }

    walk_relocations(headers, image, image_size, delta, true);

    uint32_t image_base_field = headers->pe_header_offset + PE_SIGNATURE_SIZE +
                                PE_FILE_HEADER_SIZE + PE_OPT_IMAGE_BASE_OFFSET;
    memcpy((uint8_t *) image + image_base_field, &load_base, sizeof(load_base));

    return PeOk;
}
