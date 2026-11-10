/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The F95D image's decoder (forever95/disk_image.h): pure, so the host tests
 * hold it on images of their own, and the RAM disk trusts nothing in an
 * image until it has passed here.
 */

#include "forever95/disk_image.h"

static uint32_t word_at(const uint8_t *bytes, uint32_t offset)
{
    return (uint32_t) bytes[offset] | (uint32_t) bytes[offset + 1] << 8 |
           (uint32_t) bytes[offset + 2] << 16 | (uint32_t) bytes[offset + 3] << 24;
}

/* Each kept page costs its number and its bytes. */
#define KEPT_PAGE_COST (4U + DISK_IMAGE_PAGE_SIZE)

disk_image_error_t disk_image_read_header(const uint8_t *header, uint32_t module_size,
                                          DiskImage *image)
{
    if (module_size < DISK_IMAGE_HEADER_SIZE || word_at(header, 0) != DISK_IMAGE_MAGIC) {
        return DiskImageBadMagic;
    }
    if (word_at(header, 4) != DISK_IMAGE_VERSION) {
        return DiskImageBadVersion;
    }

    uint32_t sectors = word_at(header, 16);
    uint32_t pages = word_at(header, 20);

    if (word_at(header, 8) != DISK_IMAGE_SECTOR_SIZE ||
        word_at(header, 12) != DISK_IMAGE_PAGE_SIZE || sectors == 0 ||
        sectors % DISK_IMAGE_PAGE_SECTORS != 0 || pages > sectors / DISK_IMAGE_PAGE_SECTORS ||
        word_at(header, 24) != 0 || word_at(header, 28) != 0) {
        return DiskImageBadGeometry;
    }
    if (pages > (module_size - DISK_IMAGE_HEADER_SIZE) / KEPT_PAGE_COST ||
        module_size - DISK_IMAGE_HEADER_SIZE != pages * KEPT_PAGE_COST) {
        return DiskImageBadSize;
    }

    image->sectors = sectors;
    image->pages = pages;

    return DiskImageOk;
}

disk_image_error_t disk_image_check_index(const DiskImage *image, const uint32_t *index)
{
    uint32_t disk_pages = image->sectors / DISK_IMAGE_PAGE_SECTORS;

    for (uint32_t i = 0; i < image->pages; i++) {
        if (index[i] >= disk_pages || (i != 0 && index[i] <= index[i - 1])) {
            return DiskImageBadIndex;
        }
    }

    return DiskImageOk;
}

uint32_t disk_image_page_offset(const DiskImage *image, const uint32_t *index, uint32_t page)
{
    uint32_t low = 0;
    uint32_t high = image->pages;

    while (low < high) {
        uint32_t middle = low + (high - low) / 2;

        if (index[middle] < page) {
            low = middle + 1;
        } else {
            high = middle;
        }
    }
    if (low == image->pages || index[low] != page) {
        return 0;
    }

    return DISK_IMAGE_HEADER_SIZE + 4U * image->pages + DISK_IMAGE_PAGE_SIZE * low;
}
