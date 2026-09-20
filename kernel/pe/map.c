/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "format.h"

#include "libk.h"

static bool regions_overlap(const uint8_t *a, uint32_t a_size, const uint8_t *b, uint32_t b_size)
{
    return a < b + b_size && b < a + a_size;
}

pe_error_t pe_map_image(const PeHeaders *headers, const uint8_t *file, uint32_t file_size,
                        void *destination, uint32_t destination_size)
{
    if (destination_size != headers->size_of_image) {
        return PeBadImageSize;
    }

    uint8_t *image = (uint8_t *) destination;

    /*
     * ADR-010: the module is copied into kernel-owned storage before mapping,
     * precisely so that the bootloader's placement can never overlap the
     * image. Checking it here turns that convention into something the code
     * enforces rather than something the caller is trusted to have done.
     */
    if (regions_overlap(file, file_size, image, destination_size)) {
        return PeSourceOverlapsImage;
    }

    /*
     * Zeroing the whole image first is what produces .bss and the tail of
     * every section whose virtual size exceeds its raw data. Nothing later
     * has to zero anything by hand.
     */
    memset(image, 0, destination_size);

    uint32_t headers_size = headers->size_of_headers;
    if (headers_size > file_size) {
        headers_size = file_size;
    }

    memcpy(image, file, headers_size);

    for (size_t i = 0; i < headers->sections_len; i++) {
        const PeSection *section = &headers->sections[i];
        uint32_t copy_size = pe_section_copy_size(section);

        if (copy_size == 0) {
            continue;
        }

        /*
         * Already checked while parsing, but the mapper writes through these
         * numbers rather than merely reading them, so it does not inherit
         * anyone else's bounds checking.
         */
        if ((uint64_t) section->pointer_to_raw_data + copy_size > file_size) {
            return PeSectionOutsideFile;
        }

        if ((uint64_t) section->virtual_address + copy_size > destination_size) {
            return PeSectionOutsideImage;
        }

        memcpy(image + section->virtual_address, file + section->pointer_to_raw_data, copy_size);
    }

    return PeOk;
}
