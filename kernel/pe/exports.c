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

static bool table_fits(uint32_t rva, uint32_t count, uint32_t entry_size, uint32_t image_size)
{
    return (uint64_t) rva + (uint64_t) count * entry_size <= image_size;
}

static bool name_terminated(const uint8_t *image, uint32_t image_size, uint32_t rva)
{
    if (rva == 0 || rva >= image_size) {
        return false;
    }

    for (uint32_t i = rva; i < image_size; i++) {
        if (image[i] == '\0') {
            return true;
        }
    }

    return false;
}

pe_error_t pe_exports_read(IMAGE_DATA_DIRECTORY directory, const void *image, uint32_t image_size,
                           PeExports *out)
{
    const uint8_t *bytes = image;

    memset(out, 0, sizeof(*out));

    if (directory.Size == 0 && directory.VirtualAddress == 0) {
        return PeOk;
    }

    if (directory.Size < PE_EXPORT_DIRECTORY_SIZE ||
        !table_fits(directory.VirtualAddress, directory.Size, 1, image_size)) {
        return PeBadExportDirectory;
    }

    uint32_t base = directory.VirtualAddress;

    out->directory_rva = directory.VirtualAddress;
    out->directory_size = directory.Size;
    out->ordinal_base = read_u32(bytes, base + PE_EXPORT_BASE_OFFSET);
    out->functions_len = read_u32(bytes, base + PE_EXPORT_NUMBER_OF_FUNCTIONS_OFFSET);
    out->names_len = read_u32(bytes, base + PE_EXPORT_NUMBER_OF_NAMES_OFFSET);
    out->functions_rva = read_u32(bytes, base + PE_EXPORT_ADDRESS_OF_FUNCTIONS_OFFSET);
    out->names_rva = read_u32(bytes, base + PE_EXPORT_ADDRESS_OF_NAMES_OFFSET);
    out->name_ordinals_rva = read_u32(bytes, base + PE_EXPORT_ADDRESS_OF_NAME_ORDINALS_OFFSET);

    /* Every name refers to a function, so there can be no more names than those. */
    if (out->functions_len > PE_MAX_EXPORTS || out->names_len > out->functions_len) {
        return PeBadExportDirectory;
    }

    if (!table_fits(out->functions_rva, out->functions_len, PE_EXPORT_FUNCTION_SIZE, image_size) ||
        !table_fits(out->names_rva, out->names_len, PE_EXPORT_NAME_SIZE, image_size) ||
        !table_fits(out->name_ordinals_rva, out->names_len, PE_EXPORT_NAME_ORDINAL_SIZE,
                    image_size)) {
        return PeBadExportDirectory;
    }

    for (uint32_t i = 0; i < out->functions_len; i++) {
        if (read_u32(bytes, out->functions_rva + i * PE_EXPORT_FUNCTION_SIZE) >= image_size) {
            return PeBadExportDirectory;
        }
    }

    for (uint32_t i = 0; i < out->names_len; i++) {
        uint32_t name = read_u32(bytes, out->names_rva + i * PE_EXPORT_NAME_SIZE);
        uint16_t index = read_u16(bytes, out->name_ordinals_rva + i * PE_EXPORT_NAME_ORDINAL_SIZE);

        if (index >= out->functions_len || !name_terminated(bytes, image_size, name)) {
            return PeBadExportDirectory;
        }
    }

    return PeOk;
}

/*
 * The format's own marker for a forwarder: the "address" points back into the
 * export directory, at a "DLL.Name" string, rather than at code or data.
 */
static pe_export_lookup_t function_at(const PeExports *exports, const uint8_t *image,
                                      uint32_t index, uint32_t *rva_out)
{
    uint32_t rva = read_u32(image, exports->functions_rva + index * PE_EXPORT_FUNCTION_SIZE);

    if (rva == 0) {
        return PeExportMissing;
    }

    if (rva >= exports->directory_rva && rva - exports->directory_rva < exports->directory_size) {
        return PeExportForwarded;
    }

    *rva_out = rva;

    return PeExportFound;
}

pe_export_lookup_t pe_exports_find_name(const PeExports *exports, const void *image,
                                        const char *name, uint32_t *rva_out)
{
    const uint8_t *bytes = image;
    uint32_t low = 0;
    uint32_t high = exports->names_len;

    while (low < high) {
        uint32_t middle = low + (high - low) / 2;
        uint32_t name_rva = read_u32(bytes, exports->names_rva + middle * PE_EXPORT_NAME_SIZE);
        int order = strcmp(name, (const char *) bytes + name_rva);

        if (order == 0) {
            uint16_t index =
                read_u16(bytes, exports->name_ordinals_rva + middle * PE_EXPORT_NAME_ORDINAL_SIZE);
            return function_at(exports, bytes, index, rva_out);
        }

        if (order < 0) {
            high = middle;
        } else {
            low = middle + 1;
        }
    }

    return PeExportMissing;
}

pe_export_lookup_t pe_exports_find_ordinal(const PeExports *exports, const void *image,
                                           uint32_t ordinal, uint32_t *rva_out)
{
    if (ordinal < exports->ordinal_base ||
        ordinal - exports->ordinal_base >= exports->functions_len) {
        return PeExportMissing;
    }

    return function_at(exports, image, ordinal - exports->ordinal_base, rva_out);
}
